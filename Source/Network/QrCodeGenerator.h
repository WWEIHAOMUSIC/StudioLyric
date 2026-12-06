#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace studiolyric
{

// 零依赖标准 ISO/IEC 18004 QR Code 编码器（Byte 模式，自动选用 V2-M / V3-M / V5-L 单块版本）
struct QrMatrix
{
    int size = 0;
    std::vector<uint8_t> modules; // size * size, 1 = 深色模块, 0 = 浅色模块

    bool isValid() const noexcept { return size > 0 && static_cast<int>(modules.size()) == size * size; }

    bool get(int row, int col) const noexcept
    {
        if (row < 0 || row >= size || col < 0 || col >= size)
            return false;
        return modules[static_cast<size_t>(row * size + col)] != 0;
    }
};

class QrCodeGenerator
{
public:
    static QrMatrix encodeText(const std::string& utf8Text);
};

} // namespace studiolyric
