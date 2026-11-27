<p align="center">
  <picture>
    <source
      media="(prefers-color-scheme: dark)"
      srcset="./screenshot/avalanche-forecast-dark.png"
    />
    <source
      media="(prefers-color-scheme: light)"
      srcset="./screenshot/avalanche-forecast-light.png"
    />
  <img
    src="./screenshot/avalanche-forecast-light.png"
    alt="Avalanche Forecast running in the desktop simulator"
    width="315"
  />
  </picture>
</p>

# Avalanche Forecast for CardputerZero

The avalanche forecast for your area, on the CardputerZero: [Avalanche Canada](https://avalanche.ca) in Canada, the [avalanche.org](https://avalanche.org) centers in the United States, and the [EAWS](https://www.avalanches.org) warning services across Europe.

Pick a location once and the app downloads its forecast at launch and every hour while it runs. The last forecast is saved, so it still shows with no connection.

A simplified port of [esp32_avalanche](https://github.com/rprouse/esp32_avalanche) (an ESP32 wall display) to the CardputerZero's 320x170 screen and keyboard. The weather pages from that project are not included. Built from the [CardputerZero application template](https://github.com/CardputerZero/Template).

> [!CAUTION]
> This app is a convenience, not a substitute for reading the full forecast from your avalanche center, getting avalanche training, and making your own decisions in the field.

## Pages

### Danger

Danger ratings by elevation band, coloured with the five-level avalanche danger scale (the North American and European scales use the same levels and colours). Days that have passed are faded.

- **Canada**: the next three days for the alpine, treeline and below-treeline bands.
- **United States**: today and tomorrow for the upper, middle and lower bands, or the overall danger when the center publishes only a summary.
- **Europe**: the bulletin's day for each elevation band it uses (for example above and below 2600 m), split into morning and afternoon when the danger changes during the day.

The top line shows when the forecast was issued and when it was downloaded. It warns when the forecast may be stale:

| Warning | When |
| --- | --- |
| `Not yet updated, issued ...` (amber) | More than 2 hours past the forecast's `validUntil` time. |
| `Expired, issued ...` (red) | More than 24 hours past `validUntil`. |
| `Clock not set, issued ...` (amber) | The device clock isn't set, so the app can't tell how old the forecast is. |
| `Offline, saved ...` (top right) | The download failed, so the saved forecast is shown. |

### Problems

One avalanche problem at a time, with an aspect and elevation rose (centre: highest band, outside: lowest; affected areas in blue), elevations, aspects, likelihood or frequency and stability, expected size and the forecaster's comment.

<p align="center"><img src="./screenshot/avalanche-forecast-problems.png" alt="Problems page for a region in Tyrol" width="315" /></p>

### Details

The forecast's text, one section at a time, in the language you chose: for example highlights, travel advice, avalanche, snowpack and weather summaries, and an About section with the full region name, forecaster, issue times and a link to the full forecast.

<p align="center"><img src="./screenshot/avalanche-forecast-details.png" alt="Details page with a Swiss bulletin in French" width="315" /></p>

### Location

Pick a country, then a region, then (when the forecast is published in more than one) a language. Your choice is saved (see [Build Options](#build-options) for the file). On first launch the app opens here.

<p align="center"><img src="./screenshot/avalanche-forecast-location.png" alt="Country list on the Location page" width="315" /></p>

- **Canada**: 44 towns, passes and ski areas, each a point inside an Avalanche Canada forecast region. English or French (Quebec defaults to French).
- **United States**: every avalanche.org forecast zone (107, with Colorado split into its named zones), in English.
- **Europe**: every micro-region of the EAWS bulletin services (about 570 in 16 countries). Each region lists the languages its service publishes, with the country's language first; where that isn't published, English.

US forecasts show danger for the upper, middle and lower elevation bands, today and tomorrow. Some
centers publish only a text summary on avalanche.org, or nothing (the Utah Avalanche Center
publishes on its own site); those zones show the overall danger from the avalanche.org map, and
About links to the center's page.

European forecasts come from the bulletin files the EAWS services publish (mirrored at
static.avalanche.report). The Danger page has one row per elevation band the bulletin uses (for
example "Above 2600m" and "Below 2600m", or "All") and a column for the day, split into morning
and afternoon when the danger changes during the day. Tomorrow's bulletin is shown once it is
published (usually around 17:00). Forecast text is in the chosen language; where a service
doesn't translate its bulletins, it is in the service's own language. Labels stay in English.

The lists are generated by `tools/gen_locations.py` (see [Location Lists](#location-lists)).

## Keys

Arrow keys are `Z` / `X` / `C` / `F` (left / down / right / up), with or without `Fn`.

| Key | Action |
| --- | --- |
| `4` / `5` / `6` | Danger / Problems / Details page |
| `7` | Location list |
| `R` | Download the forecast now |
| `8` or `T` | Light / dark theme |
| Left / Right | Previous / next problem or details section |
| Up / Down | Scroll the problem or section text |
| `ESC` | Back to the Danger page |
| Hold `ESC` | Exit (from the Danger page) |
| `Fn`+`H` | Keyboard help, forecast sources and disclaimer (`Fn`+Up/Down to scroll) |

Location list (letters jump here, so use `Fn` for the arrows):

| Key | Action |
| --- | --- |
| `Fn`+Up / Down | Move |
| `Fn`+Left / Right | Page up / down |
| `A`-`Z` | Jump to the next entry starting with that letter |
| `OK` (Enter) | Open the country / pick the region / pick the language |
| `ESC` | Back one step; from the country list, back without changing |

## Data Source

No API keys are needed. Each source is a `ForecastProvider` (see [Project Overview](#project-overview)).

- **Canada**: `GET https://api.avalanche.ca/forecasts/{en|fr}/products/point?lat=..&long=..` returns the forecast for the region containing the point (about 8 KB of JSON).
- **United States**: `GET https://api.avalanche.org/v2/public/product?type=forecast&center_id=..&zone_id=..` for the zone's forecast, plus `GET https://api.avalanche.org/v2/public/products/map-layer/<center>` for the overall danger, time zone and link (only the zone's part is kept).
- **Europe**: `GET https://static.avalanche.report/eaws_bulletins/<date>/<date>-<service>[.<lang>].json`, the CAAMLv6 bulletins of every EAWS service. Only the bulletin covering the region is kept while parsing (the Swiss file is about 5 MB).
- The app checks at launch, every hour while running, and every 2 minutes after a failed download. `R` downloads immediately. The last forecast is saved and shown when offline.
- Text fields arrive as HTML (or plain text with `*` lists) and are converted to plain UTF-8 text.
- The device needs a working network connection and the `ca-certificates` package (a dependency of the Debian package) to verify the HTTPS connection.

### Attribution and Disclaimer

Forecasts are the work of [Avalanche Canada](https://avalanche.ca), the US avalanche centers published through [avalanche.org](https://avalanche.org), and the [European Avalanche Warning Services](https://www.avalanches.org) (bulletins via [avalanche.report](https://avalanche.report)). This app is not affiliated with or endorsed by any of them.

Forecasts may be late, incomplete or shortened to fit the screen. Always read the full official forecast and get avalanche training before entering avalanche terrain. Use at your own risk.

## Location Lists

`src/model/locations_data.cpp` is generated; don't edit it by hand. Re-run the generator each
season to pick up new zones, regions, services and languages:

```shell
python tools/gen_locations.py
```

It reads the avalanche.org map layer for the US (expanding Colorado's grouped zones into named zones), and for Europe every micro-region that received
an EAWS bulletin on a set of mid-season dates (named from regions.avalanches.org), probing which
language files each bulletin service publishes. Canada is a curated list inside the script.

## Project Overview

The app keeps the template's MVVM-style structure around LVGL:

- **Platform**: `src/platform/http_fetcher.*` runs downloads on a worker thread so the LVGL loop never blocks.
- **Model**: a `ForecastProvider` per source (`avcan_provider.*` for Canada, `avorg_provider.*` for the US, `eaws_provider.*` for Europe) maps its API onto the shared `Forecast` model in `forecast.*`; `forecast_model.*` holds the location, forecast, download state and page selections; `locations.*` is the location list.
- **View model**: `BaseViewModel` owns the fetcher, schedules downloads on an LVGL timer, reads and writes the forecast cache, and publishes changes through LVGL subjects.
- **View**: one screen per page under `src/view/screens/`, re-rendered when the forecast or theme subjects change.

## Repository Layout

```text
.
├── assets/                 # Runtime assets used by the app
│   ├── applications/       # Desktop/app launcher metadata
│   ├── audio/              # Audio resources
│   ├── fonts/              # TTF fonts loaded through FreeType
│   └── images/             # Image resources
├── screenshot/             # Simulator screenshots for supported desktop platforms
├── src/
│   ├── app/                # Application lifecycle, asset loading, screen management
│   ├── config/             # LVGL config headers for desktop and device builds
│   ├── logger/             # Project logging wrapper
│   ├── model/              # Base application data model
│   ├── platform/           # Platform input/hardware integration
│   ├── reactive/           # LVGL observer subjects and binding helpers
│   ├── view/               # Theme, UI constants, screens, and widgets
│   │   ├── screens/        # Page-level LVGL screens
│   │   └── widgets/        # Reusable LVGL widgets such as nav bar and icon button
│   ├── viewmodel/          # BaseViewModel and UI-facing actions/state subjects
│   └── main.cpp            # Program entry point
├── CMakeLists.txt          # Build graph, dependencies, options, targets
├── CMakePresets.json       # Desktop/device configure and build presets
└── README.md
```

### Modules

- `src/app/asset_manager.*`: resolves runtime assets from the optional CMake asset root, source tree `assets/`, and installed `/usr/share/<APP_NAME>/` path.
- `src/app/screen_manager.cpp`: switches LVGL screens when the current page subject changes.
- `src/platform/http_fetcher.*`: HTTPS GETs on a worker thread (WinHTTP on Windows, libcurl elsewhere) and the cache file helpers.
- `src/model/forecast.*`: provider-neutral forecast model (bands, days, problems, text sections), HTML-to-text, ISO 8601 times and danger-scale colours.
- `src/model/forecast_provider.*`: the `ForecastProvider` interface (URLs to try, response parser) and `provider_for()`.
- `src/model/avcan_provider.*`: Avalanche Canada provider (JSON via nlohmann/json).
- `src/model/avorg_provider.*`: avalanche.org provider (zone product plus the center's map layer, combined into one cached document).
- `src/model/eaws_provider.*`: EAWS provider (CAAMLv6 bulletins; keeps only the location's bulletin while parsing).
- `src/model/json_helpers.h`: lenient JSON accessors shared by the providers.
- `src/model/locations.*`: locations, countries and language names, built from the generated table.
- `src/model/locations_data.cpp`: the generated location table (see [Location Lists](#location-lists)).
- `src/model/forecast_model.*`: chosen location, latest forecast, download state and page selections.
- `src/view/screens/danger_screen.*`, `problems_screen.*`, `details_screen.*`, `location_screen.*`: the four pages.
- `src/app/desktop_simulator_frame.*`: owns the desktop SDL window, renderer, high-resolution shell textures, input, and LVGL texture composition.
- `src/config/lv_conf_desktop.h`: desktop LVGL rendering settings.
- `src/config/lv_conf_cm0.h`: embedded Linux/CardputerZero LVGL settings.
- `src/platform/linux_input.*`: Linux evdev keypad support and desktop SDL keyboard routing for nav buttons.
- `src/reactive/subjects.*`: typed wrappers around LVGL subjects.
- `src/reactive/bindings.*`: helper bindings for labels, theme, widget values, flags, states, and events.
- `src/view/widgets/navbar.*`: bottom navigation bar and icon-button action mapping.
- `src/view/widgets/icon_button.*`: transparent icon button with font/color/theme support.

## Build Options

Common CMake cache options:

| Option | Default | Description |
| --- | --- | --- |
| `USE_DESKTOP` | `ON` | Build SDL desktop simulator when `ON`; build embedded Linux target when `OFF`. |
| `APP_NAME` | `avalanche-forecast` | Application name used by installed asset lookup. |
| `APP_ASSETS_ROOT` | empty | Optional runtime asset root. Expected layout includes `fonts/`, `images/`, etc. |
| `APP_CONFIG_FILE` | platform default | Optional config path. Defaults to `config/avalanche-forecast.conf` for desktop builds and `/etc/avalanche-forecast.conf` for device builds. |
| `APP_KEY_INPUT_DEVICE` | empty | Optional Linux evdev device path, e.g. `/dev/input/event0`. Empty means auto-scan `/dev/input/event*`. |
| `APP_FRAMEBUFFER_DEVICE` | `/dev/fb0` | Linux framebuffer device used by embedded builds when `APP_USE_DRM=OFF`. |
| `APP_USE_DRM` | `OFF` | Use LVGL's Linux DRM/KMS backend instead of fbdev for embedded builds. |
| `APP_DRM_DEVICE` | `/dev/dri/card0` | DRM device path used when `APP_USE_DRM=ON`. |
| `APP_DRM_CONNECTOR_ID` | `-1` | DRM connector id used when `APP_USE_DRM=ON`; `-1` auto-selects. |

Asset lookup order:

1. `APP_ASSETS_ROOT` when provided by CMake
2. source-tree `assets/` for development
3. `/usr/share/<APP_NAME>/` for installed deployments

Settings live in `config/avalanche-forecast.conf`. It ships with no location; after picking one it looks like:

```ini
[application]
dark_mode=no

[location]
name=Fernie, BC
country=CA
provider=avcan
service=
region=
latitude=49.5040
longitude=-115.0631
language=en
```

Set `dark_mode` to `yes` or `no`. The parser also accepts `true`/`false` and `1`/`0`. The
`[location]` section is written when you pick a location in the app:

| Key | Meaning |
| --- | --- |
| `provider` | `avcan` (Avalanche Canada), `avorg` (avalanche.org, US) or `eaws` (Europe) |
| `service`, `region` | US: avalanche center and zone id (`NWAC`, `3030`). Europe: bulletin service and micro-region (`CH`, `CH-4115`). Empty for Canada. |
| `latitude`, `longitude` | Canada: any point inside a forecast region |
| `language` | Language of the forecast text, e.g. `en`, `fr`, `de` |

You can set any point inside an Avalanche Canada forecast region by hand (a section with only
`name`, `latitude` and `longitude` also works); it then appears first in the Canada list. With no
location, the app opens on the location list.

Installed device builds use `/etc/avalanche-forecast.conf` as the system default. Changing the
theme or location writes a per-user override to
`$XDG_CONFIG_HOME/avalanche-forecast/avalanche-forecast.conf`, or
`~/.config/avalanche-forecast/avalanche-forecast.conf` when `XDG_CONFIG_HOME` is not set. The
per-user file takes precedence on the next launch. The last downloaded forecast is saved next to it
as `forecast-cache.json`.

> [!WARNING]
> Desktop builds read and write `config/avalanche-forecast.conf` in the repository, and that file
> is installed as `/etc/avalanche-forecast.conf` by the Debian package. Don't commit a location
> picked in the simulator, or every install will start with it. The simulator's forecast cache
> (`config/forecast-cache.json`) is git-ignored.

## Desktop Builds

Desktop builds are intended for fast UI development. LVGL renders at the device-native `320x170` resolution, while SDL composites that texture into a hardware-accelerated, high-DPI simulator window with the full-resolution device shell.

Current dependencies info:

| Dependency | Version | Source | Notes |
| --- | --- | --- | --- |
| LVGL | `v9.5.0` | `CMakeLists.txt` FetchContent | Main GUI framework. |
| fmt | `12.1.0` | System package manager or `vcpkg.json` override | Logging and formatted strings. |
| libpng | `1.6.48` | System package manager or `vcpkg.json` override | PNG image decoding support for LVGL. |
| libjpeg-turbo | `3.1.3` | System package manager or `vcpkg.json` override | JPEG image decoding support for LVGL. |
| zlib | `1.3.1` | System package manager or `vcpkg.json` override | Compression dependency used by image libraries. |
| SDL2 | `2.32.54` | System package manager or `vcpkg.json` override | Desktop simulator display and input backend. |
| FreeType | `2.13.3` | System package manager or `vcpkg.json` override | Runtime TTF font rendering. |
| nlohmann/json | `3.12.0` | `CMakeLists.txt` FetchContent | Parses the forecast. |
| libcurl | system | System package manager (Linux, macOS) | HTTPS downloads. Windows uses the built-in WinHTTP instead. |

> Windows vcpkg installs use the versions above through manifest mode, with the registry baseline pinned in `vcpkg-configuration.json`.

### Linux Desktop

Debian/Ubuntu dependencies:

```shell
sudo apt update
sudo apt install -y \
  build-essential \
  cmake \
  ninja-build \
  libpng-dev \
  libjpeg-dev \
  libfmt-dev \
  libsdl2-dev \
  libfreetype-dev \
  libcurl4-openssl-dev \
  zlib1g-dev
```

> [!NOTE]
> Minimal CMake version is 3.31.0 (in coordinate with Debian 13 trixie), for Ubuntu user you can install latest cmake via `snap`
> and run following cmake command with `/snap/bin/cmake`.


Configure:

```shell
cmake --preset linux-x86-64
```

Build:

```shell
cmake --build --preset linux-x86-64-dbg
# alternatively, you can run release build
# cmake --build --preset linux-x86-64-rel
```

Run:

```shell
./build/linux-x86-64/Debug/avalanche-forecast
# or launch release build
# ./build/linux-x86-64/Release/avalanche-forecast
```

### macOS Desktop

Install the Apple command-line tools:

```shell
xcode-select --install
```

Install dependencies with Homebrew:

```shell
brew install \
  cmake \
  ninja \
  libpng \
  jpeg \
  fmt \
  sdl2 \
  freetype \
  dpkg \
  zlib
```

Configure for Apple Silicon:

```shell
cmake --preset darwin-arm64
```

Build:

```shell
cmake --build --preset darwin-arm64-dbg
# alternatively, you can run release build
# cmake --build --preset darwin-arm64-rel
```

Run:

```shell
./build/darwin-arm64/Debug/avalanche-forecast
# or launch release build
# ./build/darwin-arm64/Release/avalanche-forecast
```

For Intel macOS, use the `darwin-x86-64` configure preset and matching build preset:

```shell
cmake --preset darwin-x86-64
cmake --build --preset darwin-x86-64-dbg
# alternatively, you can run release build
# cmake --build --preset darwin-x86-64-rel
./build/darwin-x86-64/Debug/avalanche-forecast
# or launch release build
# ./build/darwin-x86-64/Release/avalanche-forecast
```

### Windows Desktop

Install CMake and Ninja:

```powershell
winget install Kitware.CMake
winget install Ninja-build.Ninja
```

Install a C++ toolchain. Choose one of the following.

MSVC Build Tools:

```powershell
winget install Microsoft.VisualStudio.BuildTools
```

In the Visual Studio installer, enable **Desktop development with C++** and make sure MSVC and a Windows SDK are selected.

MinGW-w64:

```powershell
winget install BrechtSanders.WinLibs.POSIX.UCRT
```
Alternatively, you can download from [`winlibs`](https://winlibs.com/).

Install vcpkg:

```powershell
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat -disableMetrics
```

Configure environmental variables for current terminal:

```
$env:VCPKG_ROOT="C:\vcpkg"
$env:PATH="$env:VCPKG_ROOT;$env:PATH"
```

> [!TIP]
> Change `VCPKG_ROOT` to your vcpkg installation directory if it is located elsewhere.
>
> These environment variables are **session-scoped**, meaning they only apply to the current terminal session.
> Once the terminal is closed, the variables will be lost and need to be set again in a new session.
> If you want to a persist environment variable
> ```powershell
> setx VCPKG_ROOT "C:\vcpkg"
> ```


Configure and build with MSVC:

> [!IMPORTANT]
> These steps require launching CMake from a **Developer Command Prompt** or **Developer PowerShell** provided by Visual Studio.
>
> This ensures that the MSVC environment (compiler, linker, and Windows SDK paths) is properly initialized.
>
> Without this environment setup, CMake may fail to detect or correctly configure the MSVC toolchain.

```powershell
cmake --preset win32-msvc
cmake --build --preset win32-msvc-dbg
.\build\msvc\Debug\avalanche-forecast.exe

# alternatively for release build
# cmake --build --preset win32-msvc-rel
# .\build\msvc\Release\avalanche-forecast.exe
```

Configure and build with MinGW-w64:

> [!IMPORTANT]
> These steps require a properly configured MinGW-w64 toolchain in your system PATH.
>
> Please ensure the following compilers are available in the current terminal session:
> - gcc
> - g++
> - ld
> - ar
>
> You can verify the setup by running:
> ```powershell
> gcc --version
> g++ --version
> ```
>
> If these commands are not recognized, you must add MinGW-w64 `bin` directory to your PATH before configuring CMake.

```powershell
cmake --preset win32-mingw64
cmake --build --preset win32-mingw64-dbg
.\build\mingw64\Debug\avalanche-forecast.exe

# alternatively for release build
# cmake --build --preset win32-mingw64-rel
#.\build\mingw64\Release\avalanche-forecast.exe
```
> [!NOTE]
> `VCPKG` will handle the dependencies during CMake configuration process automatically,
> this may take several minutes depend on you network connection.

## CardputerZero Cross Build

This preset builds an aarch64 Linux target from a host machine with an `aarch64-linux-gnu-gcc/g++` toolchain.
The BSP at `.cache/sdk_bsp-src` is treated as a sysroot: headers, libraries, startup objects, and pkg-config metadata are resolved from that directory first.
If that directory does not exist on the first configure, the toolchain downloads and extracts `sdk_bsp.tar.gz` automatically before CMake runs compiler checks.

Install a cross compile toolchain:

+ Debian

```shell
sudo apt install crossbuild-essential-arm64
```
+ MacOS

```shell
brew install aarch64-unknown-linux-gnu
```

> [!NOTE]
> On Windows, it's recommended to use WSL for cross build
> or you can download [cross compile tools](https://sysprogs.com/getfile/2542/raspberry64-gcc14.2.0.exe) and configure the `PATH` yourself

Configure:

```shell
cmake --preset cp0-cross
```

Build:

```shell
cmake --build --preset cp0-cross-dbg
# or release build
# cmake --build --preset cp0-cross-rel
```

Deploy the release package to your device after filling in your device user and IP:

```shell
REMOTE_USER=<user> REMOTE_HOST=<device-ip> ./deploy.sh
```

By default, the debian package is copied to '$HOME' folder, normally it's under '/home/\<user\>'.

On your device, install the copied package with `apt` and replace the package file name with the one you copied:

```shell
sudo apt install --no-install-recommends ./AvalancheForecast_0.1.2_rev1_arm64.deb
```


## Development Guide

### Navigation Keys

The bottom nav bar maps hardware/keyboard keys `4` to `8` to its five buttons, left to right: Danger, Problems, Details, Location and light/dark theme. The current page's icon is highlighted. Arrow keys, Enter, ESC, `R` and `T` are handled in `ShortcutController` (`src/app/app.cpp`). See [Keys](#keys) for the full list.

### Adding a Screen

1. Add a new page enum value in `src/model/base_model.h`.
2. Add the page transition/state logic in `BaseModel` and `BaseViewModel`.
3. Create a screen under `src/view/screens/` deriving from `BaseScreen`.
4. Extend `ScreenManager` to load the new screen when the page subject changes.
5. Update `NavBar` icons and callbacks as needed.

### Adding a Widget

1. Derive from `BaseWidgets`.
2. Implement `build()` and create LVGL objects under `parent_`.
3. Use `reactive::bind_*` helpers for text, style, state, or event bindings.
4. Keep LVGL observer lifetimes object-bound whenever possible with `lv_subject_add_observer_obj` or `reactive::observe_obj`.

### Fonts and Assets

Device builds use Noto Sans CJK Medium for the default bold text and Noto Sans CJK Regular for regular-weight text. They are loaded through FreeType from:

```text
/usr/share/fonts/opentype/noto/NotoSansCJK-Medium.ttc
/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc
```

When either system font is unavailable, the UI falls back to LVGL's built-in Montserrat fonts, which
only cover ASCII. Desktop builds use Noto Sans CJK when installed, otherwise a system font with
accented letters (Segoe UI on Windows, Noto Sans or DejaVu Sans on Linux, Arial on macOS), so
forecast text in French, German, Polish, ... shows correctly in the simulator too. Runtime icon and other asset fonts remain under:

```text
assets/fonts/
/usr/share/<APP_NAME>/fonts/
```

You can also provide an asset root at configure time:

```shell
cmake --preset darwin-arm64 -DAPP_ASSETS_ROOT=/path/to/assets
```


## Debian Package

Debian packages are produced with CPack and written to `dist/`. The package file name follows:

```text
<AppName>_<Version>_<Revision>_arm64.deb
```

Default example:

```text
dist/AvalancheForecast_0.1.2_rev1_arm64.deb
```

Package layout:

| Path | Content |
| --- | --- |
| `/usr/bin/avalanche-forecast` | Application executable. |
| `/etc/avalanche-forecast.conf` | System-default application settings (theme, location). |
| `/usr/share/avalanche-forecast/` | Runtime assets: fonts, images, audio. |
| `/usr/share/APPLaunch/applications/avalanche-forecast.desktop` | APPLaunch launcher entry. |
| `/usr/share/APPLaunch/share/images/avalanche-forecast*.png` | APPLaunch launcher icons/fallbacks. |
| `/usr/share/doc/avalanche-forecast/` | README and third-party asset license notes. |

Build and package:

```shell
cmake --preset cp0-cross
cmake --build --preset cp0-cross-rel
cpack --preset cp0-cross-deb
```

Or run the full configure, release build, and package flow with one workflow preset:

```shell
cmake --workflow --preset cp0-cross-package
```

> [!NOTE]
> Use Debian based Linux host with CPack generator
> as other OS may not resolve the dependencies correctly
> no full dpkg, dpkg-shlibdeps, objdump and readelf support

# Contributing

If you have better framework designs on Embedded Linux or build system practice, feel free to let us know.

# License

Project released under MIT license. More license information can be found in assets folder.
