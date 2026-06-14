# cpp-postman (Native GUI)

A lightweight, native desktop API client (Postman alternative) written in C++ using Dear ImGui.

## Features
- Native desktop GUI (no Electron / browser)
- Full HTTP + HTTPS support (via OpenSSL)
- Request builder (Method, URL, Headers, Body)
- GraphQL support
- Response viewer with pretty printing
- Reuses battle-tested socket + OpenSSL code

## Build Instructions

### Prerequisites

**macOS**
```bash
brew install glfw glew openssl
```

**Ubuntu / Debian**
```bash
sudo apt update
sudo apt install build-essential cmake libglfw3-dev libglew-dev libssl-dev
```

**Windows**
- Use vcpkg or install GLFW + OpenSSL manually + Visual Studio

### Step 1: Get Dear ImGui

```bash
git clone https://github.com/ocornut/imgui.git
```

Place the `imgui` folder next to this project (or update the path in CMakeLists.txt).

### Step 2: Build

```bash
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

The executable `cpp-postman-gui` will be created in the `build` folder.

## Usage

Run the application:

```bash
./cpp-postman-gui
```

Enter URL, select method, add headers/body if needed, then click **Send**.

## Project Structure

```
cpp-postman-gui/
├── CMakeLists.txt
├── README.md
├── src/
│   └── main.cpp          # Main application (GUI + HTTP client)
└── imgui/                # Dear ImGui (you clone this)
```

## Suggested GitHub Repository Name

Recommended names (in order):

1. **cpp-postman** ← Best choice
2. **postman-cpp**
3. **native-postman**
4. **impostman** (ImGui + Postman)

## License

MIT (feel free to use and modify)

## Contributing

This is a from-scratch style educational project. Contributions to improve the GUI are welcome!