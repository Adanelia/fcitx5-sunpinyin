# fcitx5-sunpinyin

让SunPinyin再次伟大！

适用于 Fcitx 5 的 Sunpinyin 输入法引擎，基于[libsunpinyin](https://github.com/sunpinyin/sunpinyin)。
本项目以[fcitx5-chewing](https://github.com/fcitx/fcitx5-chewing)为模板，移植 fcitx4 的[fcitx-sunpinyin](https://github.com/fcitx/fcitx-sunpinyin)。

## 依赖要求

运行时：

- Fcitx 5.1.13 或更新版本
- libsunpinyin 2.0.4 或更新版本
- Sunpinyin 语言模型数据（Arch Linux 上为 `sunpinyin-data`）

构建时：

- CMake 3.16 或更新版本
- Ninja 或 Make
- pkg-config 和 gettext
- Fcitx 5 开发文件，包括标点模块头文件
- libsunpinyin 开发文件
- 构建测试时需要的 Fcitx 5 TestFrontend 开发文件（`ENABLE_TEST=On`，默认启用）

## 构建与安装

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
sudo cmake --install build
```

如需不构建测试，请添加 `-DENABLE_TEST=Off`。

## 许可证

本项目使用 GPL-2.0-or-later 许可证。
详见[`LICENSES/GPL-2.0-or-later.txt`](LICENSES/GPL-2.0-or-later.txt)。
