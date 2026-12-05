# MatrixRain for Windows 11

**English** · [Русский](README.ru.md)

MatrixRain is a Matrix-inspired screensaver written in C++17 using Win32 GDI. Green cascades of katakana, digits, and symbols fall against a black background. Each stream has its own speed, trail length, and brightness. A dimmer background layer adds depth, and the program draws its own glyphs without relying on installed fonts.

![Green streams of falling characters in MatrixRain](MatrixRain-preview.gif)

## 1. Install MatrixRain

1. Download [MatrixRain.scr for Windows x64](https://github.com/Alumolin/MatrixRain/releases/download/v0.1.0/MatrixRain.scr). No compilation is needed. If you built it yourself, use `build\MatrixRain.scr` instead.
2. Move the file from Downloads to a permanent folder, such as `D:\MatrixRain`. Keep the `.scr` file in that location after installation.
3. Right-click `MatrixRain.scr` and choose **Install**. In Windows 11, this command may be under **Show more options**. Then set the wait time using the steps below.

### If Install is missing or AutoCAD opens the file

You can install the screensaver without changing the `.scr` file association. Press **Win + R**, enter this command with the full path to your own file, and press **Enter**:

```bat
rundll32.exe desk.cpl,InstallScreenSaver "D:\MatrixRain\MatrixRain.scr"
```

This calls the [built-in Windows screensaver installation function](https://learn.microsoft.com/en-us/windows/win32/devnotes/scrnsave-exe). Alternatively, copy the file to `C:\Windows\System32` (if Windows is installed on `C:`), approve the administrator prompt, and reopen Screen Saver Settings. You do not need to copy it there if installation from your own folder worked.

## 2. Enable and configure the screensaver

1. Press **Win + I** and go to **Personalization → Lock screen → Screen saver**.
2. In **Screen Saver Settings**, select **MatrixRain** from the **Screen saver** list.
3. To change the speed or density, click **Settings**, choose your preferences, and click **OK**.
4. In **Wait**, enter how many minutes of inactivity should pass before the screensaver starts. Use **1** minute for a quick test.
5. Select **On resume, display logon screen** if you want to return to the Windows sign-in screen when exiting the screensaver.
6. Click **Preview** to check the animation and press **Esc** to exit. Click **Apply → OK**, then leave the computer idle to confirm it starts automatically.

If the preview works but the display turns off before the screensaver starts, set the screensaver's wait time shorter than the display timeout. To turn the screensaver off, select **(None)** in the same list.

## Test without installing

To see the animation without installing anything, open PowerShell in the folder containing `MatrixRain.scr` and run:

```powershell
Copy-Item -LiteralPath '.\MatrixRain.scr' -Destination '.\MatrixRain.exe'
Start-Process '.\MatrixRain.exe' -ArgumentList '/s'
```

This runs a copy without changing the AutoCAD file association. Keep the original `.scr` if you want Windows to start it after a period of inactivity.

## Build with Visual Studio 2022

You need the MSVC C++ compiler and the Windows SDK. Both are available through the **Desktop development with C++** workload in Visual Studio Installer. Visual Studio Build Tools also works.

Open **x64 Native Tools Command Prompt for VS 2022** and change to the folder containing `build.cmd`. Replace the example path with your own.

```bat
cd /d "D:\MatrixRain"
build.cmd
build\MatrixRain.scr /s
```

The script creates `build\MatrixRain.scr`. Run the same steps in **x86 Native Tools Command Prompt for VS 2022** for a 32-bit build.

### Build manually

```bat
if not exist build mkdir build
rc /nologo /c65001 /fo build\MatrixRain.res MatrixRain.rc
cl /nologo /std:c++17 /O2 /W4 /EHsc /utf-8 /MT /DUNICODE /D_UNICODE /Fobuild\MatrixRain.obj MatrixRain.cpp build\MatrixRain.res /link /SUBSYSTEM:WINDOWS /INCREMENTAL:NO /OUT:build\MatrixRain.scr user32.lib gdi32.lib advapi32.lib
```

`rc` compiles the settings dialog resources. `cl` compiles the C++ code and invokes the linker to create the `.scr` executable. The `/MT` flag links the MSVC runtime statically.

## How the effect works

- In `rain.hpp`, the `shapes` array defines glyphs as strokes. For example, `"12828717"` draws コ by connecting (1, 2), (8, 2), (8, 7), and (1, 7). At startup, `Atlas::build` renders masks in two sizes and caches them for reuse.
- Each stream has a head position (`head`), a speed in rows per second (`velocity`), and a trail length (`length`). `Scene::advance` moves the head according to the elapsed time. Entering a new row adds a glyph, and some glyphs along the trail change over time.
- `Scene::drawLayer` dims glyphs farther from the head. The first two glyphs are brighter, and this is where you can change the colour palette. `Scene::draw` renders the background streams before the foreground.
- `MatrixRain.cpp` handles input, timing, and rendering through Win32 GDI. Full-screen mode creates a separate window for each monitor. In preview mode, Windows passes a parent window handle, and MatrixRain renders inside it.

| Command | Action |
| --- | --- |
| `MatrixRain.scr /s` | Run the screensaver on all monitors |
| `MatrixRain.scr /c` | Open the speed and density settings |
| `MatrixRain.scr /p HWND` | Render a preview inside the window supplied by Windows |

Microsoft reference: [Configure a screen saver in Windows](https://support.microsoft.com/en-us/windows/experience/configure-a-screen-saver-in-windows) · [Build a native C++ program from the command line](https://learn.microsoft.com/en-us/cpp/build/walkthrough-compiling-a-native-cpp-program-on-the-command-line?view=msvc-170)
