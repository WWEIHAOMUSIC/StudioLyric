# Contributing to StudioLyric

Thank you for your interest in contributing to **StudioLyric**! Whether you are an audio engineer reporting a DAW quirk or a C++/JUCE developer submitting a pull request, your help makes vocal recording smoother for everyone.

## Ways to Contribute

- **Report Bugs**: Open a [Bug Report](https://github.com/WWEIHAOMUSIC/StudioLyric/issues/new?template=bug_report.yml) with your DAW version, macOS/OS version, and reproduction steps.
- **Suggest Studio Features**: Share real vocal-booth workflows via a [Feature Request](https://github.com/WWEIHAOMUSIC/StudioLyric/issues/new?template=feature_request.yml).
- **Submit Pull Requests**: Bug fixes, Windows/Linux cross-platform porting, DAW compatibility improvements, and test cases are warmly welcomed.

## Development Workflow

1. Fork the repository and create a feature branch from `main`:
   ```bash
   git checkout -b feat/your-feature-name
   ```
2. Build in Release mode and run the unit test suite before pushing:
   ```bash
   cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release
   ctest --test-dir build --output-on-failure -V
   ```
3. Keep audio processing strictly real-time safe (no locks, heap allocations, or blocking I/O in `processBlock`).
4. Open a Pull Request describing the change and how you tested it.

## License

By contributing to StudioLyric, you agree that your contributions will be licensed under the **GNU Affero General Public License v3.0 (AGPL-3.0)** as specified in [LICENSE](LICENSE).
