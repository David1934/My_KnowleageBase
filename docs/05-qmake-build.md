# My_KnowleageBase qmake 构建说明（Release / Debug 双版本）

## 1. 说明

项目同时提供两套构建入口：

| 构建系统 | 文件 | 用途 |
| --- | --- | --- |
| CMake | `CMakeLists.txt` | 主构建方式，跨平台推荐 |
| qmake | `My_KnowleageBase.pro` | 使用 Qt 自带 qmake，便于快速产出 Release / Debug 两个版本 |

两套工程使用**同一套源码**，输出目录互不覆盖：

| 构建配置 | Windows 产物 | Linux 产物 |
| --- | --- | --- |
| Release | `bin/release/My_KnowleageBase.exe` | `bin/release/My_KnowleageBase` |
| Debug | `bin/debug/My_KnowleageBase.exe` | `bin/debug/My_KnowleageBase` |

中间文件分别放在各自的构建目录中，因此两个版本可以同时保留。

---

## 2. Windows（Qt 官方 MinGW 工具链）

### 2.1 准备

1. 已按 [04-build-setup-guide.md](04-build-setup-guide.md) 安装 Qt 6.x 的 **MinGW 64-bit** 组件。
2. 从开始菜单打开 Qt 的 MinGW 命令行，例如：

   ```text
   Qt 6.8.1 (MinGW 13.1.0 64-bit)
   ```

3. 验证 qmake 与 make 可用：

   ```bat
   qmake --version
   mingw32-make --version
   ```

   如果提示找不到命令，说明没有在 Qt MinGW 命令行中操作，回到第 2 步。

### 2.2 构建 Release 版本

```bat
cd /d C:\path\to\My_KnowleageBase
mkdir build-release
cd build-release
qmake -spec win32-g++ CONFIG+=release CONFIG-=debug ..\My_KnowleageBase.pro
mingw32-make -j8
```

成功后产物：

```text
C:\path\to\My_KnowleageBase\bin\release\My_KnowleageBase.exe
```

### 2.3 构建 Debug 版本

使用**另一个构建目录**：

```bat
cd /d C:\path\to\My_KnowleageBase
mkdir build-debug
cd build-debug
qmake -spec win32-g++ CONFIG+=debug CONFIG-=release ..\My_KnowleageBase.pro
mingw32-make -j8
```

成功后产物：

```text
C:\path\to\My_KnowleageBase\bin\debug\My_KnowleageBase.exe
```

### 2.4 运行与 DLL 注意事项

- **Release 版本**：使用 Qt 的 release 运行库。在 Qt MinGW 命令行中可直接运行：

  ```bat
  ..\bin\release\My_KnowleageBase.exe
  ```

  若复制到其他目录或双击运行，先复制运行库：

  ```bat
  windeployqt --release ..\bin\release\My_KnowleageBase.exe
  ```

- **Debug 版本**：使用 Qt 的 debug 运行库（如 `Qt6Cored.dll`）。仍在 Qt MinGW 命令行中运行最省事：

  ```bat
  ..\bin\debug\My_KnowleageBase.exe
  ```

  需要独立分发时：

  ```bat
  windeployqt --debug ..\bin\debug\My_KnowleageBase.exe
  ```

> 不要把 Debug 的 Qt DLL 混入 Release 目录，反之亦然；两个目录保持独立即可。

### 2.5 清理

```bat
cd /d C:\path\to\My_KnowleageBase
rmdir /s /q build-release
rmdir /s /q build-debug
rmdir /s /q bin
```

---

## 3. Linux（Ubuntu / Debian 为例）

### 3.1 准备

安装 Qt 开发包与 qmake：

```bash
sudo apt update
sudo apt install -y build-essential qt6-base-dev qt6-base-dev-tools
```

验证：

```bash
qmake6 --version
make --version
```

如果系统没有 `qmake6` 命令，可以尝试：

```bash
/usr/lib/qt6/bin/qmake6 --version
```

或使用 Qt 官方安装器中的 qmake：

```bash
~/Qt/6.8.1/gcc_64/bin/qmake --version
```

下文统一以 `qmake6` 为例；若你的环境只有 `qmake`（Qt5），把命令中的 `qmake6` 换成 `qmake` 即可。

### 3.2 构建 Release 版本

```bash
cd ~/path/to/My_KnowleageBase
mkdir -p build-release
cd build-release
qmake6 CONFIG+=release CONFIG-=debug ../My_KnowleageBase.pro
make -j"$(nproc)"
```

产物：

```text
~/path/to/My_KnowleageBase/bin/release/My_KnowleageBase
```

### 3.3 构建 Debug 版本

```bash
cd ~/path/to/My_KnowleageBase
mkdir -p build-debug
cd build-debug
qmake6 CONFIG+=debug CONFIG-=release ../My_KnowleageBase.pro
make -j"$(nproc)"
```

产物：

```text
~/path/to/My_KnowleageBase/bin/debug/My_KnowleageBase
```

### 3.4 运行

```bash
../bin/release/My_KnowleageBase
```

或：

```bash
../bin/debug/My_KnowleageBase
```

需要在图形桌面会话中运行。Debug 版本在 Linux 上同样链接系统 Qt 库，不需要额外的“debug 版 Qt”。

### 3.5 清理

```bash
cd ~/path/to/My_KnowleageBase
rm -rf build-release build-debug bin
```

---

## 4. Release 与 Debug 的差异

| 项目 | Release | Debug |
| --- | --- | --- |
| 优化 | 开启（`-O2`） | 关闭（`-O0`） |
| 调试信息 | 无（或极少） | `-g`，可断点调试 |
| Qt 宏 | 定义 `QT_NO_DEBUG` | 保留 `QT_DEBUG` 相关行为 |
| Windows Qt 库 | `Qt6Core.dll` 等 release 库 | `Qt6Cored.dll` 等 debug 库 |
| 体积 / 速度 | 更小、更快 | 更大、更慢 |
| 用途 | 发布、日常使用 | 排查崩溃、单步调试 |

切换配置时**不要复用同一个构建目录**，本项目按配置区分了 `DESTDIR`、`OBJECTS_DIR`、`MOC_DIR`；按照上文分别使用 `build-release` 与 `build-debug` 即可。

---

## 5. 使用 Qt Creator（可选）

1. 用 Qt Creator 打开 `My_KnowleageBase.pro`。
2. 选择一个 MinGW 或 GCC 的 Kit。
3. 在左下角构建配置中选择 **Release** 或 **Debug**。
4. 点击构建，产物仍会进入 `bin/release` 或 `bin/debug`。

Qt Creator 会自行创建影子构建目录，不需要手动执行 qmake。

---

## 6. 常见问题

| 现象 | 原因 | 解决 |
| --- | --- | --- |
| `qmake: command not found` | 未在 Qt 环境中 | Windows 用 Qt MinGW 命令行；Linux 安装 `qt6-base-dev-tools` 或使用 qmake 完整路径 |
| `mingw32-make: command not found` | MinGW 未加入 PATH | 重新打开 Qt MinGW 命令行 |
| 生成了 VS 工程 / 使用 MSVC | qmake 默认 spec 不对 | 显式加 `-spec win32-g++` |
| `Unknown module(s) in QT: concurrent` | Qt 安装不完整 | 重新安装 Qt Base（Concurrent 属于 Qt Base） |
| Debug 版启动报缺少 DLL | 缺少 Qt debug 运行库 | 在 Qt 命令行运行，或执行 `windeployqt --debug` |
| Release 与 Debug 产物互相覆盖 | 使用了同一个构建目录 | 分别使用 `build-release` 与 `build-debug` |
| 新增源码后 qmake 构建找不到文件 | qmake 不自动扫描目录 | 在 `My_KnowleageBase.pro` 的 `SOURCES` / `HEADERS` 中补充，并重新执行 qmake |
| Linux 下提示 `Could not load the Qt platform plugin "xcb"` | 缺少运行库或不在桌面会话 | 安装 `libxcb-cursor0`，在图形桌面中运行 |

---

## 7. 与 CMake 工程的同步维护

`My_KnowleageBase.pro` 与 `CMakeLists.txt` 是两份独立维护的文件。新增、删除或重命名源码时，需要**同时**更新：

- `CMakeLists.txt` 的 `APP_SOURCES`
- `My_KnowleageBase.pro` 的 `SOURCES` / `HEADERS`

否则会出现 CMake 能编译、qmake 缺文件（或相反）的情况。修改 `.pro` 后必须重新执行一次 `qmake`，再执行 `make` / `mingw32-make`。
