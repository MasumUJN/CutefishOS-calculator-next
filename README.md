# Calculator for Cutefish

A native C++20 calculator for Cutefish Desktop. It uses Cutefish Toolkit and offers Basic, Scientific, Programmer, and unit conversion modes, with calculation history in Basic and Scientific.

This independent development version builds on the upstream [Cutefish Calculator](https://github.com/cutefishos/calculator) source and uses a separate application ID and package name, `cutefish-calculator-next`, for side-by-side testing.

## Build and test

On Debian 13 or CutefishOS, install a C++20 compiler, CMake, Ninja, Gettext, Cutefish Toolkit with its development files, and GoogleTest.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

On a Cutefish Wayland session, launch the executable with `./build/cutefish-calculator-next`. The desktop launcher uses the stock Calculator theme icon.

## License

BSD-3-Clause. See [LICENSE](LICENSE) and the attribution in individual files.
