#include "QrCodeGenerator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace studiolyric
{

namespace
{

struct VersionSpec
{
    int version = 2;
    int size = 25;
    int totalDataCodewords = 28;
    int ecCodewords = 16;
    int ecFormatBits = 0; // M=0 (00), L=1 (01)
    int alignCenter = 18;
    int maxByteCapacity = 26;
};

// 严格采用 ISO/IEC 18004 单 RS 块标准规格，覆盖最长达 106 字节的局域网 URL
constexpr VersionSpec kSpecs[] = {
    { 2, 25,  28, 16, 0 /* M */, 18,  26 },
    { 3, 29,  44, 26, 0 /* M */, 22,  42 },
    { 5, 37, 108, 26, 1 /* L */, 30, 106 }
};

struct GfTables
{
    std::array<uint8_t, 512> exp {};
    std::array<uint8_t, 256> log {};

    GfTables()
    {
        int x = 1;
        for (int i = 0; i < 255; ++i)
        {
            exp[static_cast<size_t>(i)] = static_cast<uint8_t>(x);
            log[static_cast<size_t>(x)] = static_cast<uint8_t>(i);
            x <<= 1;
            if ((x & 0x100) != 0)
                x ^= 0x11D;
        }
        for (int i = 255; i < 512; ++i)
            exp[static_cast<size_t>(i)] = exp[static_cast<size_t>(i - 255)];
    }

    uint8_t mul(uint8_t a, uint8_t b) const noexcept
    {
        if (a == 0 || b == 0)
            return 0;
        return exp[static_cast<size_t>(log[a]) + static_cast<size_t>(log[b])];
    }
};

const GfTables& gf()
{
    static const GfTables tables;
    return tables;
}

std::vector<uint8_t> computeReedSolomon(const std::vector<uint8_t>& data, int ecCount)
{
    const auto& g = gf();

    // 生成多项式 G(x) = Π_{i=0}^{ecCount-1} (x - α^i)
    std::vector<uint8_t> gen = { 1 };
    for (int i = 0; i < ecCount; ++i)
    {
        std::vector<uint8_t> next(gen.size() + 1, 0);
        const uint8_t root = g.exp[static_cast<size_t>(i)];
        for (size_t j = 0; j < gen.size(); ++j)
        {
            next[j] ^= gen[j];
            next[j + 1] ^= g.mul(gen[j], root);
        }
        gen = std::move(next);
    }

    std::vector<uint8_t> rem(static_cast<size_t>(ecCount), 0);
    for (uint8_t byte : data)
    {
        const uint8_t factor = byte ^ rem[0];
        std::rotate(rem.begin(), rem.begin() + 1, rem.end());
        rem.back() = 0;
        if (factor != 0)
        {
            for (int j = 0; j < ecCount; ++j)
                rem[static_cast<size_t>(j)] ^= g.mul(gen[static_cast<size_t>(j + 1)], factor);
        }
    }
    return rem;
}

int computeFormatBits(int ecFormatBits, int maskPattern) noexcept
{
    const int data5 = (ecFormatBits << 3) | (maskPattern & 7);
    int rem = data5 << 10;
    for (int i = 4; i >= 0; --i)
    {
        if ((rem & (1 << (i + 10))) != 0)
            rem ^= (0x537 << i);
    }
    return ((data5 << 10) | rem) ^ 0x5412;
}

bool maskCondition(int mask, int r, int c) noexcept
{
    switch (mask)
    {
        case 0: return ((r + c) % 2) == 0;
        case 1: return (r % 2) == 0;
        case 2: return (c % 3) == 0;
        case 3: return ((r + c) % 3) == 0;
        case 4: return (((r / 2) + (c / 3)) % 2) == 0;
        case 5: return (((r * c) % 2) + ((r * c) % 3)) == 0;
        case 6: return ((((r * c) % 2) + ((r * c) % 3)) % 2) == 0;
        case 7: return ((((r + c) % 2) + ((r * c) % 3)) % 2) == 0;
        default: return false;
    }
}

void writeFormatBits(std::vector<uint8_t>& m, int size, int formatBits)
{
    auto setBit = [&](int r, int c, int bitIndex) {
        m[static_cast<size_t>(r * size + c)] = static_cast<uint8_t>((formatBits >> bitIndex) & 1);
    };

    // 副本 1：左上定位符周围（bit 14 -> bit 0）
    setBit(8, 0, 14);
    setBit(8, 1, 13);
    setBit(8, 2, 12);
    setBit(8, 3, 11);
    setBit(8, 4, 10);
    setBit(8, 5, 9);
    setBit(8, 7, 8);
    setBit(8, 8, 7);
    setBit(7, 8, 6);
    setBit(5, 8, 5);
    setBit(4, 8, 4);
    setBit(3, 8, 3);
    setBit(2, 8, 2);
    setBit(1, 8, 1);
    setBit(0, 8, 0);

    // 副本 2：左下（bit 14..8）+ 右上（bit 7..0）
    for (int i = 0; i < 7; ++i)
        setBit(size - 1 - i, 8, 14 - i);
    for (int i = 0; i < 8; ++i)
        setBit(8, size - 8 + i, 7 - i);
}

int evaluatePenalty(const std::vector<uint8_t>& m, int size)
{
    int penalty = 0;
    auto at = [&](int r, int c) -> uint8_t { return m[static_cast<size_t>(r * size + c)]; };

    // 规则 1：同色连续 >= 5 个
    for (int r = 0; r < size; ++r)
    {
        int runLen = 1;
        for (int c = 1; c < size; ++c)
        {
            if (at(r, c) == at(r, c - 1))
                ++runLen;
            else
            {
                if (runLen >= 5)
                    penalty += 3 + (runLen - 5);
                runLen = 1;
            }
        }
        if (runLen >= 5)
            penalty += 3 + (runLen - 5);
    }

    for (int c = 0; c < size; ++c)
    {
        int runLen = 1;
        for (int r = 1; r < size; ++r)
        {
            if (at(r, c) == at(r - 1, c))
                ++runLen;
            else
            {
                if (runLen >= 5)
                    penalty += 3 + (runLen - 5);
                runLen = 1;
            }
        }
        if (runLen >= 5)
            penalty += 3 + (runLen - 5);
    }

    // 规则 2：2x2 同色块
    for (int r = 0; r < size - 1; ++r)
    {
        for (int c = 0; c < size - 1; ++c)
        {
            const uint8_t v = at(r, c);
            if (v == at(r, c + 1) && v == at(r + 1, c) && v == at(r + 1, c + 1))
                penalty += 3;
        }
    }

    // 规则 4：深浅模块比例失衡
    int dark = 0;
    for (uint8_t v : m)
        dark += (v != 0 ? 1 : 0);
    const int total = size * size;
    const int k = std::abs(dark * 20 - total * 10) / total;
    penalty += k * 10;

    return penalty;
}

} // namespace

QrMatrix QrCodeGenerator::encodeText(const std::string& utf8Text)
{
    QrMatrix result;
    if (utf8Text.empty())
        return result;

    const VersionSpec* chosen = nullptr;
    for (const auto& spec : kSpecs)
    {
        if (static_cast<int>(utf8Text.size()) <= spec.maxByteCapacity)
        {
            chosen = &spec;
            break;
        }
    }
    if (chosen == nullptr)
        return result;

    // 1. 构造 Byte 模式数据码字
    std::vector<uint8_t> bitStream;
    auto pushBits = [&](uint32_t value, int bitCount) {
        for (int i = bitCount - 1; i >= 0; --i)
            bitStream.push_back(static_cast<uint8_t>((value >> i) & 1U));
    };

    pushBits(0b0100, 4); // Byte Mode
    pushBits(static_cast<uint32_t>(utf8Text.size()), 8);
    for (char ch : utf8Text)
        pushBits(static_cast<unsigned char>(ch), 8);

    const int capacityBits = chosen->totalDataCodewords * 8;
    const int terminatorBits = std::min(4, capacityBits - static_cast<int>(bitStream.size()));
    for (int i = 0; i < terminatorBits; ++i)
        bitStream.push_back(0);

    while ((bitStream.size() % 8) != 0)
        bitStream.push_back(0);

    std::vector<uint8_t> dataCodewords;
    dataCodewords.reserve(static_cast<size_t>(chosen->totalDataCodewords));
    for (size_t i = 0; i < bitStream.size(); i += 8)
    {
        uint8_t byte = 0;
        for (size_t b = 0; b < 8; ++b)
            byte = static_cast<uint8_t>((byte << 1) | bitStream[i + b]);
        dataCodewords.push_back(byte);
    }

    const uint8_t padBytes[2] = { 0xEC, 0x11 };
    int padIdx = 0;
    while (static_cast<int>(dataCodewords.size()) < chosen->totalDataCodewords)
    {
        dataCodewords.push_back(padBytes[padIdx & 1]);
        ++padIdx;
    }

    // 2. 计算 Reed-Solomon 纠错码字并拼接
    const auto ecCodewords = computeReedSolomon(dataCodewords, chosen->ecCodewords);
    std::vector<uint8_t> allCodewords = dataCodewords;
    allCodewords.insert(allCodewords.end(), ecCodewords.begin(), ecCodewords.end());

    // 3. 布置功能图形（定位符、分隔符、时序线、校正符、暗模块与格式区占位）
    const int size = chosen->size;
    std::vector<uint8_t> base(static_cast<size_t>(size * size), 0);
    std::vector<uint8_t> isFunc(static_cast<size_t>(size * size), 0);

    auto setFunc = [&](int r, int c, bool dark) {
        if (r < 0 || r >= size || c < 0 || c >= size)
            return;
        base[static_cast<size_t>(r * size + c)] = dark ? 1 : 0;
        isFunc[static_cast<size_t>(r * size + c)] = 1;
    };

    auto drawFinder = [&](int topR, int leftC) {
        for (int dr = -1; dr <= 7; ++dr)
        {
            for (int dc = -1; dc <= 7; ++dc)
            {
                const int r = topR + dr;
                const int c = leftC + dc;
                if (r < 0 || r >= size || c < 0 || c >= size)
                    continue;
                const bool inBorder = (dr == 0 || dr == 6 || dc == 0 || dc == 6) && dr >= 0 && dr <= 6 && dc >= 0 && dc <= 6;
                const bool inCore = (dr >= 2 && dr <= 4 && dc >= 2 && dc <= 4);
                setFunc(r, c, inBorder || inCore);
            }
        }
    };

    drawFinder(0, 0);
    drawFinder(0, size - 7);
    drawFinder(size - 7, 0);

    // 时序图形
    for (int i = 8; i < size - 8; ++i)
    {
        setFunc(6, i, (i % 2) == 0);
        setFunc(i, 6, (i % 2) == 0);
    }

    // 校正图形（5x5）
    const int ac = chosen->alignCenter;
    for (int dr = -2; dr <= 2; ++dr)
    {
        for (int dc = -2; dc <= 2; ++dc)
        {
            const int dist = std::max(std::abs(dr), std::abs(dc));
            setFunc(ac + dr, ac + dc, dist != 1);
        }
    }

    // 固定暗模块 (4*version + 9, 8)
    setFunc(size - 8, 8, true);

    // 格式信息区域占位
    for (int i = 0; i <= 8; ++i)
    {
        if (i != 6)
        {
            isFunc[static_cast<size_t>(8 * size + i)] = 1;
            isFunc[static_cast<size_t>(i * size + 8)] = 1;
        }
    }
    for (int i = 0; i < 7; ++i)
        isFunc[static_cast<size_t>((size - 1 - i) * size + 8)] = 1;
    for (int i = 0; i < 8; ++i)
        isFunc[static_cast<size_t>(8 * size + (size - 8 + i))] = 1;

    // 4. 之字形填充数据与纠错位
    size_t bitIdx = 0;
    const size_t totalBits = allCodewords.size() * 8;
    bool upward = true;

    for (int rightCol = size - 1; rightCol >= 1; rightCol -= 2)
    {
        if (rightCol == 6)
            --rightCol;

        for (int step = 0; step < size; ++step)
        {
            const int r = upward ? (size - 1 - step) : step;
            for (int dx = 0; dx < 2; ++dx)
            {
                const int c = rightCol - dx;
                const size_t idx = static_cast<size_t>(r * size + c);
                if (isFunc[idx] != 0)
                    continue;

                uint8_t bit = 0;
                if (bitIdx < totalBits)
                {
                    bit = static_cast<uint8_t>((allCodewords[bitIdx / 8] >> (7 - (bitIdx % 8))) & 1U);
                    ++bitIdx;
                }
                base[idx] = bit;
            }
        }
        upward = !upward;
    }

    // 5. 遍历 8 种掩码并选择惩罚分最低的最优掩码
    int bestPenalty = std::numeric_limits<int>::max();
    std::vector<uint8_t> bestModules;

    for (int mask = 0; mask < 8; ++mask)
    {
        auto candidate = base;
        for (int r = 0; r < size; ++r)
        {
            for (int c = 0; c < size; ++c)
            {
                const size_t idx = static_cast<size_t>(r * size + c);
                if (isFunc[idx] == 0 && maskCondition(mask, r, c))
                    candidate[idx] ^= 1;
            }
        }

        writeFormatBits(candidate, size, computeFormatBits(chosen->ecFormatBits, mask));
        const int penalty = evaluatePenalty(candidate, size);
        if (penalty < bestPenalty)
        {
            bestPenalty = penalty;
            bestModules = std::move(candidate);
        }
    }

    result.size = size;
    result.modules = std::move(bestModules);
    return result;
}

} // namespace studiolyric
