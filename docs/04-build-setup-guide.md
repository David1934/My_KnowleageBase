# My_KnowleageBase 构建环境准备指南（Windows / Linux）

## 1. 文档说明

本文面向**从零开始**的开发者，描述在 Windows 与 Linux 上准备构建环境、编译本项目的完整步骤。

- 不需要安装 Visual Studio / MSVC / Windows SDK。
- Windows 使用 **Qt 官方 MinGW 工具链 + CMake + Ninja**。
- Linux 使用发行版自带的 **GCC + CMake + Ninja + Qt 开发包**。
- 本文只描述环境准备与构建命令；项目源码位于仓库根目录 `My_KnowleageBase/`。

项目构建要求：

| 项目 | 要求 |
| --- | --- |
| CMake | ≥ 3.16 |
| C++ 标准 | C++17 |
| Qt | Qt 6.x 优先，兼容 Qt 5.12+（建议 5.15+） |
| Qt 模块 | Widgets、Concurrent |
| 生成器 | 推荐 Ninja（单配置，命令简单） |

---

## 2. Windows：Qt 官方安装器 + MinGW（推荐）

### 2.1 方案说明

Qt 官方在线安装器可以直接安装一套自洽的工具链：

```text
Qt 6.8.x 的 MinGW 64-bit 库
+ MinGW 13.x 64-bit 编译器
+ CMake
+ Ninja
```

这套组合不需要 Visual Studio，下载体积也比完整 VS 小很多。

### 2.2 准备工作

1. 确认系统为 64 位 Windows 10 / Windows 11。
2. 准备约 3 GB 磁盘空间。
3. 安装路径建议使用纯英文且不含空格，例如 `C:\Qt`；项目目录也建议避免中文与空格。
4. 打开浏览器访问 Qt 官方下载页：
   - <https://www.qt.io/download-qt-installer>
   - 若页面跳转，选择 “Download the Qt Online Installer”。

### 2.3 安装 Qt 与工具链

1. 运行下载的 `qt-online-installer-windows-x64-*.exe`。
2. 首次使用需要注册并登录 Qt 账号（免费开源账号即可）。
3. 选择 **Custom installation（自定义安装）**，不要选 “Desktop” 全量安装。
4. 在组件树中勾选：

   - `Qt` → `Qt 6.8.x` → **MinGW 64-bit**
     - 只勾选 MinGW 版本，**不要勾选 MSVC 2019/2022 版本**。
   - `Developer and Designer Tools` →
     - **MinGW 13.x 64-bit**（与上面的 Qt MinGW 版本对应）
     - **CMake**
     - **Ninja**

5. 安装目录填写 `C:\Qt`，点击安装。
6. 安装完成后，开始菜单会出现类似下面的快捷方式：

   ```text
   Qt 6.8.1 (MinGW 13.1.0 64-bit)
   ```

> 版本号可能随 Qt 更新变化，以安装器实际显示为准。关键是 **Qt 的 MinGW 组件** 与 **MinGW 编译器** 版本要对应。

### 2.4 打开正确的命令行环境

在开始菜单搜索并打开：

```text
Qt 6.8.1 (MinGW 13.1.0 64-bit)
```

它会打开一个已配置好 Qt 与 MinGW 环境变量的命令提示符。

> 不要使用普通 `cmd` 或 PowerShell 直接构建，除非你手动配置了 PATH。

### 2.5 验证工具链

在打开的命令行中依次执行：

```bat
g++ --version
cmake --version
ninja --version
where g++
where cmake
where ninja
```

期望结果：

- `g++` 输出 GCC 版本号，路径位于 `C:\Qt\Tools\mingw...\bin`。
- `cmake` 输出版本号 ≥ 3.16。
- `ninja` 输出版本号。

如果提示 `cmake` 或 `ninja` 不是内部或外部命令，执行下面的命令临时补充 PATH：

```bat
set "PATH=C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%"
```

然后再次验证：

```bat
cmake --version
ninja --version
```

> `CMake_64`、`Ninja` 等目录名以 `C:\Qt\Tools` 下的实际名称为准。

### 2.6 配置项目

进入项目根目录（包含 `CMakeLists.txt` 的目录）：

```bat
cd /d C:\path\to\My_KnowleageBase
```

执行配置命令：

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.1\mingw_64
```

参数说明：

| 参数 | 作用 |
| --- | --- |
| `-S .` | 源码目录为当前目录 |
| `-B build` | 构建目录为 `build` |
| `-G Ninja` | 使用 Ninja 生成器，避免依赖 Visual Studio |
| `-DCMAKE_BUILD_TYPE=Release` | 生成优化版本 |
| `-DCMAKE_PREFIX_PATH=...` | 指向 Qt 的 MinGW 安装目录 |

配置成功的标志：输出中出现类似

```text
Found Qt6 ...
Configuring done
Generating done
```

### 2.7 编译

```bat
cmake --build build
```

成功后会生成：

```text
build\My_KnowleageBase.exe
```

### 2.8 运行

在同一个 Qt 命令行窗口中运行：

```bat
build\My_KnowleageBase.exe
```

由于该终端已把 `C:\Qt\6.8.1\mingw_64\bin` 加入 PATH，程序可以直接找到 Qt DLL。

如果双击 exe 提示缺少 `Qt6Core.dll`，说明 Qt DLL 不在系统 PATH 中，属于正常现象，继续看下一节。

### 2.9 可选：复制运行库

把程序发给别人或双击运行时，需要把 Qt DLL 放到 exe 同目录：

```bat
C:\Qt\6.8.1\mingw_64\bin\windeployqt.exe --release build\My_KnowleageBase.exe
```

该命令会在 `build\` 下复制所需的 Qt 运行库与平台插件。

### 2.10 备选：MSYS2（不需要 Qt 账号）

如果不想注册 Qt 账号，可以使用 MSYS2 的 UCRT64 环境。此方案同样不使用 Visual Studio。

1. 安装 MSYS2：

   ```powershell
   winget install -e --id MSYS2.MSYS2
   ```

   或从 <https://www.msys2.org/> 下载安装器。

2. 从开始菜单打开 **MSYS2 UCRT64**。

3. 更新软件包（若提示关闭窗口，关闭后重新打开 UCRT64）：

   ```bash
   pacman -Syu
   ```

4. 安装编译器、CMake、Ninja 与 Qt6：

   ```bash
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc \
                      mingw-w64-ucrt-x86_64-cmake \
                      mingw-w64-ucrt-x86_64-ninja \
                      mingw-w64-ucrt-x86_64-qt6-base
   ```

5. 进入项目目录并配置（默认安装在 `C:\msys64`，如不同请调整）：

   ```bash
   cd /c/path/to/My_KnowleageBase
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
         -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
   ```

6. 编译并运行：

   ```bash
   cmake --build build
   ./build/My_KnowleageBase.exe
   ```

> MSYS2 方案编译出的 exe 依赖 UCRT64 运行库。直接分发时，建议在 MSYS2 环境中运行 `windeployqt`，或使用 Qt 官方安装器方案。

---

## 3. Linux（以 Ubuntu / Debian 为例）

### 3.1 推荐系统版本

- Ubuntu 22.04 LTS 或更新版本（系统仓库提供 Qt 6）。
- Debian 12 或更新版本。

Ubuntu 20.04 默认没有 Qt 6 开发包，可改用 Qt 官方安装器，或安装 Qt 5.15 开发包。

### 3.2 安装依赖

打开终端，执行：

```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools libgl1-mesa-dev
```

各包作用：

| 软件包 | 作用 |
| --- | --- |
| `build-essential` | GCC/G++ 与基础构建工具 |
| `cmake` | 构建系统 |
| `ninja-build` | Ninja 生成器 |
| `qt6-base-dev` | Qt6 Core / Gui / Widgets / Concurrent 开发文件 |
| `qt6-base-dev-tools` | `moc`、`uic`、`rcc` 等工具 |
| `libgl1-mesa-dev` | OpenGL 相关开发头文件 |

建议同时安装常见运行库：

```bash
sudo apt install -y libxcb-cursor0 libxkbcommon-x11-0
```

> 如果只需要编译、不运行图形界面，上述两个运行库不是必须的；但桌面运行 Qt6 程序时通常需要。

### 3.3 验证工具链

```bash
g++ --version
cmake --version
ninja --version
```

要求：

- `g++` 支持 C++17（GCC 9 及以上都可以）。
- `cmake` ≥ 3.16。
- `ninja` 可执行。

### 3.4 配置项目

```bash
cd ~/path/to/My_KnowleageBase
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

CMake 会自动在系统路径中找到 Qt6 的 `Qt6Config.cmake`，无需手动指定 `CMAKE_PREFIX_PATH`。

如果系统同时安装了 Qt5 和 Qt6，本项目会优先选择 Qt6。

### 3.5 编译

```bash
cmake --build build
```

成功后生成：

```text
build/My_KnowleageBase
```

### 3.6 运行

```bash
./build/My_KnowleageBase
```

需要在图形桌面会话中运行（X11 或 Wayland）。纯 SSH 无显示环境下启动会提示无法加载平台插件，这属于运行环境问题，不是编译错误。

### 3.7 其他发行版

#### Fedora

```bash
sudo dnf install -y gcc-c++ cmake ninja-build qt6-qtbase-devel
```

#### Arch Linux / Manjaro

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base
```

#### openSUSE

```bash
sudo zypper install -y gcc-c++ cmake ninja qt6-base-devel
```

配置与编译命令与 Ubuntu 相同。

### 3.8 可选：使用 Qt 5（5.12+）

如果系统只有 Qt5：

```bash
sudo apt install -y qtbase5-dev qtbase5-dev-tools
```

然后重新配置：

```bash
rm -rf build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

CMake 在找不到 Qt6 时会自动回退到 Qt5。Qt 5.12+ 均可编译：Qt < 5.14 时预览降级为纯文本，Qt < 5.15 时删除操作使用平台回收站兜底实现（Windows 依赖 shell32，Linux 依赖 gio）。

---

## 4. 常用命令速查

### Windows（Qt MinGW 命令行）

```bat
cd /d C:\path\to\My_KnowleageBase
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.1\mingw_64
cmake --build build
build\My_KnowleageBase.exe
```

### Linux

```bash
cd ~/path/to/My_KnowleageBase
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/My_KnowleageBase
```

### 清理后重新构建

```bash
rm -rf build        # Linux
```

```bat
rmdir /s /q build   :: Windows cmd
```

---

## 5. 常见问题与解决

| 现象 | 原因 | 解决方法 |
| --- | --- | --- |
| `CMake Error: Could not find a package configuration file provided by "Qt6"` | 没找到 Qt，或 Qt 组件未安装 | Windows 检查 `-DCMAKE_PREFIX_PATH` 是否指向 `...\mingw_64`；Linux 检查是否安装 `qt6-base-dev` |
| 找不到 `Concurrent` 模块 | Qt 安装不完整 | 确认安装了 Qt Base（含 Concurrent）；Linux 安装 `qt6-base-dev` |
| `ninja: command not found` / `CMAKE_MAKE_PROGRAM not set` | Ninja 未安装或不在 PATH | Windows 在 Qt 安装器中勾选 Ninja 并补充 PATH；Linux 安装 `ninja-build` |
| Windows 提示 `g++` 不是内部或外部命令 | 没有在 Qt MinGW 终端中操作 | 打开开始菜单的 “Qt ... (MinGW ...)” 终端，或手动把 MinGW `bin` 加入 PATH |
| Windows 链接报错或提示编译器不兼容 | Qt 与编译器 ABI 不一致（例如用 MSVC 编译却链接 MinGW 版 Qt） | 使用 Qt 安装器中的 MinGW 组件，并用同一套 MinGW 编译器 |
| 配置阶段自动选择了 Visual Studio 生成器 | 未指定 `-G Ninja`，且系统装有 VS | 明确加上 `-G Ninja` |
| `error: 'QFile' has no member named 'moveToTrash'` | 使用的源码早于兼容版本 | 更新到当前源码，已内置 Qt < 5.15 的平台回收站兜底 |
| 运行时提示缺少 `Qt6Core.dll` 等 | Qt DLL 不在 PATH | 在 Qt 终端运行，或执行 `windeployqt` |
| Linux 运行提示 `Could not load the Qt platform plugin "xcb"` | 缺少运行库或不在桌面会话 | 安装 `libxcb-cursor0`，确认在图形桌面中运行；可用 `QT_DEBUG_PLUGINS=1` 排查 |
| Linux 构建目录权限错误 | 曾用 `sudo` 执行过构建 | 删除 `build`，用普通用户重新配置；不要用 `sudo` 构建 |
| 项目路径含中文导致奇怪错误 | 部分工具链对非 ASCII 路径支持不佳 | 把项目移动到纯英文、无空格路径 |

---

## 6. 构建前检查清单

Windows：

- [ ] 已安装 Qt 6.x 的 **MinGW 64-bit** 组件
- [ ] 已安装对应的 MinGW 编译器、CMake、Ninja
- [ ] 当前命令行中 `g++`、`cmake`、`ninja` 均可执行
- [ ] 使用 `-G Ninja` 且未使用 Visual Studio 生成器
- [ ] `CMAKE_PREFIX_PATH` 指向 `C:\Qt\<版本>\mingw_64`

Linux：

- [ ] 已安装 `build-essential`、`cmake`、`ninja-build`
- [ ] 已安装 `qt6-base-dev`、`qt6-base-dev-tools`
- [ ] `g++`、`cmake`、`ninja` 均可执行
- [ ] 使用普通用户构建，未使用 `sudo`
- [ ] 在图形桌面会话中运行程序

满足以上条件后，执行：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

即可完成构建。
