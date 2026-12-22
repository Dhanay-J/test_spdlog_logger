# Setup
```bash
git clone https://github.com/Dhanay-J/test_spdlog_logger.git
cd test_spdlog_logger
chmod +x build.sh
```
* Note : For windows use msys2/mingw64 (tested)

## Build options
```bash
# CLI (default)
./build.sh
./build.sh --build 1
./build.sh -b 1

# GUI (raylib)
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


    