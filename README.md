# Setup
```bash
git clone https://github.com/Dhanay-J/test_spdlog_logger.git
cd test_spdlog_logger
chmod +x build.sh
```

## Build options
```bash
# CLI (default)
./build.sh
./build.sh --build 1
./build.sh -b 1

# GUI (wxWidgets)
./build.sh --build 2
./build.sh -b 2

# Dynamic library (pybind11 module)
./build.sh --build 3
./build.sh -b 3

# Via env var
BUILD_MODE=3 ./build.sh

# Help
./build.sh --help
```

## Deps
* cmake
* vcpkg


## Known issues :
1. Unable to initialize GTK in linux : "Error: Unable to initialize GTK+, is DISPLAY set properly?"
    * Fix : "GDK_BACKEND=x11 ./build/test_log_gui"

    