# Calculator Next for CutefishOS

Calculator Next is a native C++20 calculator for Cutefish Desktop. It adds Scientific, Programmer, and unit conversion modes to the original Cutefish Calculator. The separate `cutefish-calculator-next` package makes it possible to try both apps side by side.

**Download** [Calculator Next for amd64 (.deb)](https://github.com/MasumUJN/CutefishOS-calculator-next/releases/download/v1.0-preview.1/cutefish-calculator-next-amd64.deb) · [Release notes](https://github.com/MasumUJN/CutefishOS-calculator-next/releases/tag/v1.0-preview.1)

## Screenshots

| Basic | Convert |
| :---: | :---: |
| <img src="screenshots/basic.png" alt="Light theme Basic calculator showing 38,670 divided by 50,000 and the result 0.7734" width="340"> | <img src="screenshots/converter.png" alt="Dark theme Convert mode showing 100 square metres as 0.0001 square kilometres" width="340"> |

### Scientific with history

<img src="screenshots/scientific.png" alt="Scientific mode with pi on the display and recent calculations in the history sidebar" width="820">

### Programmer

<img src="screenshots/programmer.png" alt="Programmer mode showing hexadecimal 1F308, the Unicode preview, and binary digits" width="660">

### Mode and display settings

<img src="screenshots/menu.png" alt="View menu with the four modes, history visibility, angle units, and decimal places" width="176">

## What comes from upstream

The [original Cutefish Calculator](https://github.com/cutefishos/calculator) supplied the decimal arithmetic and expression evaluator used in Basic mode, along with the original keypad, keyboard controls, and calculation history. Calculator Next extends that foundation and still uses upstream translations and tests. The app uses [Cutefish Toolkit](https://github.com/cutefishos/cutefish-toolkit) for its desktop UI.

## What Calculator Next adds

- **Scientific mode** with trigonometry, logarithms, powers, roots, memory, and degree and radian modes.
- **Programmer mode** with octal, decimal, and hexadecimal input, bitwise operations, a grouped binary display, and ASCII and Unicode previews.
- **Convert mode** with unit selectors and a shortcut for swapping the source and target units.
- **Display and history improvements** including digit grouping as you type, configurable decimal places, a separate line for the completed calculation, and a newest-first history sidebar with copy and delete controls.
- **Additional tests** for the new modes, keyboard shortcuts, and layouts.

## Build from source

These steps target CutefishOS or Debian 13 with the signed Cutefish package repository configured. Check that APT can see a candidate for `cutefish-toolkit` before installing the dependencies.

### 1. Install the build dependencies

```sh
sudo apt update
apt-cache policy cutefish-toolkit
sudo apt install git build-essential cmake ninja-build gettext libgtest-dev cutefish-toolkit
```

### 2. Download the source

```sh
git clone https://github.com/MasumUJN/CutefishOS-calculator-next.git
cd CutefishOS-calculator-next
```

### 3. Configure, build, and test

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### 4. Launch the calculator

In a Cutefish Wayland session, run the executable from the repository root.

```sh
./build/cutefish-calculator-next
```

## License and credits

BSD 3-Clause. Thanks to Reion Wong and the Cutefish Calculator contributors for the original app. See [LICENSE](LICENSE) for the license and copyright notice.
