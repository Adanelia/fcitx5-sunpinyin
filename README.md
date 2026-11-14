# fcitx5-sunpinyin

Make SunPinyin Great Again!

Sunpinyin input method engine for Fcitx 5, based on [libsunpinyin](https://github.com/sunpinyin/sunpinyin).
This project ports the fcitx4 [fcitx-sunpinyin](https://github.com/fcitx/fcitx-sunpinyin) addon and uses [fcitx5-chewing](https://github.com/fcitx/fcitx5-chewing) as its project template.

## Requirements

Runtime:

- Fcitx 5.1.13 or newer
- libsunpinyin 2.0.4 or newer
- Sunpinyin language model data (`sunpinyin-data` on Arch Linux)

Build:

- CMake 3.16 or newer
- Ninja or Make
- pkg-config and gettext
- Fcitx 5 development files, including the punctuation module headers
- libsunpinyin development files
- Fcitx 5 TestFrontend development files when building tests (`ENABLE_TEST=On`, the default)

## Build and install

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
sudo cmake --install build
```

To build without tests, add `-DENABLE_TEST=Off`.

## License

This project is licensed under GPL-2.0-or-later.
See [`LICENSES/GPL-2.0-or-later.txt`](LICENSES/GPL-2.0-or-later.txt).
