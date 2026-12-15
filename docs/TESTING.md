# Offline checks and clean builds

Use Python 3.10 or newer from the repository root. The tests use synthetic inputs, a loopback HTTP listener, and in-memory serial responses. They never enumerate serial ports, write a device, read your board profile or require instrument firmware. No browser opens.

## Standard library checks

```sh
python -B tools/check_offline.py
```

The runner verifies the pinned SCPI command table and checks LAN address selection, pairing, lost replies, serial configuration, display traces, preset readback and event capture. It creates its own temporary files under `temp/`. The launcher tests compare the received page with the HTML embedded in `src/web.h`. Run these tests again after editing that page.

## C++ and ARM checks

Add `--native` for a C++17 compiler with GCC-compatible flags. The runner looks for `g++` and accepts `--cxx clang++`. It compiles a temporary copy of the network policy with a generated test profile and verifies the subnet, Host and Origin checks, serial input limits and timer wraparound.

Add `--arm` for GNU Arm Embedded GCC, Unicorn and pyelftools. Have `arm-none-eabi-gcc` on PATH and install the Python packages listed in [ARM.md](ARM.md) in your environment first. Either flag can be used on its own.

```sh
python -B tools/check_offline.py --native --arm
```

The ARM tests build the sender twice with one temporary pairing ID, compare both builds, verify the ELF and tar contents, and simulate 32 watcher and 25 session scenarios. The [screen test](CAPTURE.md) also compares two capture implementations with the reference encoder using 48 synthetic cases and 31 rejected layouts per implementation. The optional `--frame` argument of `tests/capture_speed.py` can replay your own saved frames. Device frames are excluded from this repository.

## Build with an example profile

These commands are for a **fresh, disposable checkout** with PlatformIO Core and the ARM compiler available on PATH. The sample gateway is fictional. Use your own trusted network settings for deployment and keep the same generated profile for the paired components. The generator refuses to replace an existing profile.

```sh
python -B tools/configure.py --gateway 10.20.30.1 --host dhcp
pio run -e front
python -B tools/build_scope.py
```

PlatformIO may download toolchains and libraries if its local cache is empty. The board image is under `.pio/build/front/` and the ARM components are under `out/arm/`. The ARM archive contains only the project-owned module and has no installer. The board profile and all build outputs are local. No Wi-Fi credentials are needed for a build.

A passing simulation checks the software paths exercised by the test. Physical compatibility, signal accuracy, display speed, deployment and recovery still require separate validation.

## Browser regression

```sh
python -B tests/ui_browser.py --preview
python -m pip install playwright
python -B tests/ui_browser.py
```

The preview command uses only the Python standard library. Open `temp/browser/preview.html` for a static instrument fixture with the actual console logic. The page replaces its transport with local responses. Only the regression runner supplies scripted control replies. No device or LAN requests are needed.

For the full run use installed Chrome, set `CHROME` to your Chromium executable, or install Playwright Chromium first. The test intercepts page requests, draws a synthetic square wave and damped response, encodes an RGB565 packet with a real CRC, and checks ten viewport sizes. It checks the seven knob targets, press and detent directions, single wheel and drag events, stale frames, cancellation, source permissions and a simulated confirmed write. Images go under `temp/browser/`. Browser testing at phone widths does not verify physical touch hardware.
