<a id="zh"></a>

<h1 align="center">DDC Input Hotkeys</h1>

<p align="center">
  按下全局快捷键直接切换 <strong>RV100mini 显示器输入源</strong>的极简 DDC/CI 工具<br />
  <sub>仅发送 VCP <code>0x60</code> · macOS AppleSiliconDDC · Fedora GNOME ddcutil · Windows 原生 API</sub>
</p>

<p align="center">
  <strong>简体中文</strong> · <a href="#en">English</a>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <code>macOS</code> · <code>Linux</code> · <code>Windows</code> · <code>DDC/CI</code> · <code>MIT</code>
</p>

---

在当前显示画面的电脑上按下 `Ctrl+Alt+;` 即可切换 RV100mini 显示器的输入源。在 Mac 上使用 Control + Option。接入 HDMI 的 Mac 会将显示器切换到 USB-C（`7`），接入 USB-C 的 Fedora GNOME 电脑则会切换回 HDMI（`5`）。

运行时刻意保持极简范围：仅发送 MCCS 输入源切换指令 VCP `0x60`。Mac 端使用采用 MIT 协议的 [AppleSiliconDDC](https://github.com/waydabber/AppleSiliconDDC) 包进行底层 I²C/DDC 通信；Linux 使用 [ddcutil](https://www.ddcutil.com/)；Windows 使用系统自带的显示器配置 API。

完整的 RV100mini 硬件识别、VCP 实验、已确认的私有输入源映射值以及已知的非活跃端口限制均记录在 [中文实验笔记](docs/experiment-notes.zh-CN.md) 中。

## Fedora GNOME

在显示器当前显示 Linux 画面时，于桌面会话中运行以下命令：

```sh
sudo dnf install ddcutil python3-gobject-base gtk4
./scripts/install-linux.py
~/.local/bin/rv100mini-input --status
```

在该环境下，`--status` 应输出 `VCP 60 SNC x07`。GNOME 会在桌面登录时加载已保存的快捷键，按下 `Ctrl+Alt+;` 时执行已安装的命令。直接运行 `~/.local/bin/rv100mini-input` 也会发送相同的 HDMI 切换指令。Linux DRM 可能会把 USB-C DisplayPort Alt Mode 连接标记为 `DP-1`，脚本会通过 EDID（`RVM:2441`）识别显示器并每次动态查找其当前 I²C 总线。

Fedora 的 `ddcutil` 软件包会在开机时加载 `i2c-dev` 并为桌面用户配置 udev 规则。如果刚安装完就遇到 `--status` 权限错误，可先对现有设备触发一次 udev 规则后重试：

```sh
sudo udevadm trigger --settle --action=add --subsystem-match=i2c-dev
~/.local/bin/rv100mini-input --status
```

卸载 Linux 快捷键与已安装命令：

```sh
./scripts/install-linux.py --uninstall
```

## macOS 构建与探测

```sh
swift build -c release --build-system native --disable-automatic-resolution
.build/release/ddc-input-hotkeys list
.build/release/ddc-input-hotkeys sources
```

## RV100mini 输入源码

该显示器使用非标准原始值，而不是其 capabilities 字符串中声明的标准 MCCS 值：

- HDMI = `5`（已确认）
- DisplayPort = `6`（推断，待接入实机 DP 设备验证）
- USB-C = `7`（已确认）

Mac 示例配置将 `Control+Option+;` 绑定到 USB-C（`7`）。

可直接测试已确认的输入源：

```sh
.build/release/ddc-input-hotkeys set 5 --display RV100mini
.build/release/ddc-input-hotkeys set 7 --display RV100mini
```

## 标准输入源码

对于其他显示器，常见标准输入源码如下：

- `hdmi1` = `0x11`
- `hdmi2` = `0x12`
- `displayport1` = `0x0F`
- `displayport2` = `0x10`
- `usbc` = `0x1B`

许多显示器的 USB-C 输入在协议层会以 DisplayPort 标识。CLI 与配置文件均支持直接填写十进制或十六进制原始编码。

```sh
.build/release/ddc-input-hotkeys set hdmi1 --display "Other Monitor"
.build/release/ddc-input-hotkeys set displayport1 --display "Other Monitor"
```

部分显示器在切走当前端口后将不再响应来自非活跃端口的指令。初次测试时请确保显示器物理输入切换按键触手可及。

## 手动运行守护进程

先复制并按需编辑示例配置：

```sh
mkdir -p "$HOME/Library/Application Support/DDCInputHotkeys"
cp config.example.json "$HOME/Library/Application Support/DDCInputHotkeys/config.json"
.build/release/ddc-input-hotkeys daemon
```

支持的主键包括 `0`-`9`、`A`-`Z`、`;` 和 `F1`-`F20`；支持的修饰键包括 `command`、`control`、`option` 和 `shift`。

## 开机自动启动

确认两个输入源码并按需编辑 `config.example.json` 后运行：

```sh
./scripts/install.sh
```

安装脚本会放置一个二进制文件到 `~/.local/bin`、一份配置文件到 `~/Library/Application Support/DDCInputHotkeys`，以及一个 LaunchAgent plist；不会安装包管理器或菜单栏应用。

卸载守护进程和二进制文件（保留配置文件）：

```sh
./scripts/uninstall.sh
```

## Windows

在 Windows 笔记本上直接打开 `RV100miniHotkey.exe`，程序会为当前用户启动并开启登录自启。当 RV100mini 当前显示 USB-C 时，按 `Ctrl+Alt+;` 切换至 HDMI（`5`）。可通过系统托盘图标退出程序或关闭开机自启。

使用 Zig 构建可执行文件，脚本会输出到 `.build/windows/RV100miniHotkey.exe`：

```sh
./scripts/build-windows.sh
```

## 许可证

本项目采用 [MIT](./LICENSE) 许可。

本项目依赖 commit `97af3818b9803e51412fb50cac1506db1d73b5bf` 版本的 AppleSiliconDDC，该依赖采用 MIT License，Copyright © 2021 Istvan T. 完整许可文本见 Swift Package Manager 检出的依赖目录。

---

<a id="en"></a>

<h1 align="center">DDC Input Hotkeys</h1>

<p align="center">
  Minimal hotkey tool to switch <strong>RV100mini display inputs</strong> via DDC/CI<br />
  <sub>VCP <code>0x60</code> Only · macOS AppleSiliconDDC · Fedora GNOME ddcutil · Windows Monitor API</sub>
</p>

<p align="center">
  <a href="#zh">简体中文</a> · <strong>English</strong>
  &nbsp;&nbsp;|&nbsp;&nbsp;
  <code>macOS</code> · <code>Linux</code> · <code>Windows</code> · <code>DDC/CI</code> · <code>MIT</code>
</p>

---

Press `Ctrl+Alt+;` on the computer currently displayed to switch the RV100mini.
Use Control and Option on the Mac. The Mac on HDMI switches the display to USB-C
(`7`), and the Fedora GNOME computer on USB-C switches it back to HDMI (`5`).

The runtime is intentionally narrow: it only sends MCCS input-source VCP `0x60`.
The Mac uses the MIT-licensed
[AppleSiliconDDC](https://github.com/waydabber/AppleSiliconDDC) package for
low-level I²C/DDC transport. Linux uses [ddcutil](https://www.ddcutil.com/), and
Windows uses the Windows monitor configuration API.

The complete RV100mini hardware identification, VCP experiments, confirmed
private input mappings, and known inactive-port limitation are recorded in the
[Chinese experiment notes](docs/experiment-notes.zh-CN.md).

## Fedora GNOME

Run these commands in the Linux desktop session while the monitor is showing
Linux:

```sh
sudo dnf install ddcutil python3-gobject-base gtk4
./scripts/install-linux.py
~/.local/bin/rv100mini-input --status
```

On this setup `--status` should report `VCP 60 SNC x07`. GNOME loads the saved
shortcut at desktop login and runs the installed command when you press
`Ctrl+Alt+;`.
Running `~/.local/bin/rv100mini-input` directly sends the same HDMI command.
Linux DRM may label a USB-C DisplayPort Alt Mode connection `DP-1`. The script
identifies the monitor by its EDID (`RVM:2441`) and looks up its current I²C bus
each time.

Fedora's `ddcutil` package loads `i2c-dev` at boot and supplies a udev rule for
desktop user access. If `--status` reports a permission error immediately after
installing the package, apply the rule to the existing devices and retry:

```sh
sudo udevadm trigger --settle --action=add --subsystem-match=i2c-dev
~/.local/bin/rv100mini-input --status
```

To remove the Linux shortcut and installed command:

```sh
./scripts/install-linux.py --uninstall
```

## macOS build and inspect

```sh
swift build -c release --build-system native --disable-automatic-resolution
.build/release/ddc-input-hotkeys list
.build/release/ddc-input-hotkeys sources
```

## RV100mini input codes

This monitor uses non-standard raw values instead of the MCCS values it reports
in its capabilities string:

- HDMI = `5` (confirmed)
- DisplayPort = `6` (inferred; awaiting a live DP device)
- USB-C = `7` (confirmed)

The Mac example configuration binds `Control+Option+;` to USB-C (`7`).

You can test the confirmed inputs directly:

```sh
.build/release/ddc-input-hotkeys set 5 --display RV100mini
.build/release/ddc-input-hotkeys set 7 --display RV100mini
```

## Standard input codes

For other monitors, the standard codes most likely to matter are:

- `hdmi1` = `0x11`
- `hdmi2` = `0x12`
- `displayport1` = `0x0F`
- `displayport2` = `0x10`
- `usbc` = `0x1B`

Many USB-C monitor inputs identify themselves as DisplayPort. Raw decimal or
hexadecimal codes are accepted in both the CLI and configuration file.

```sh
.build/release/ddc-input-hotkeys set hdmi1 --display "Other Monitor"
.build/release/ddc-input-hotkeys set displayport1 --display "Other Monitor"
```

Some monitors stop accepting commands from a port after switching away from it.
Keep the monitor's physical input button within reach during initial testing.

## Run the daemon manually

Copy and edit the example first:

```sh
mkdir -p "$HOME/Library/Application Support/DDCInputHotkeys"
cp config.example.json "$HOME/Library/Application Support/DDCInputHotkeys/config.json"
.build/release/ddc-input-hotkeys daemon
```

Supported keys are `0`-`9`, `A`-`Z`, `;`, and `F1`-`F20`. Supported modifiers are
`command`, `control`, `option`, and `shift`.

## Start automatically at login

After verifying both input codes and editing `config.example.json` if needed:

```sh
./scripts/install.sh
```

The installer places one binary in `~/.local/bin`, one configuration file under
`~/Library/Application Support/DDCInputHotkeys`, and one LaunchAgent plist. It
does not install a package manager or a menu-bar app.

To remove the daemon and binary while preserving configuration:

```sh
./scripts/uninstall.sh
```

## Windows

Open `RV100miniHotkey.exe` on the Windows laptop. It starts for the current user
and enables sign-in startup. With the RV100mini displaying USB-C, press
`Ctrl+Alt+;` to select HDMI (`5`). Use the notification-area icon to exit or
disable sign-in startup.

Build the executable with Zig. The script writes it to
`.build/windows/RV100miniHotkey.exe`.

```sh
./scripts/build-windows.sh
```

## License

This project is licensed under the [MIT](./LICENSE) License.

This project depends on AppleSiliconDDC at commit
`97af3818b9803e51412fb50cac1506db1d73b5bf`, which is licensed under the MIT
License and Copyright © 2021 Istvan T. See Swift Package Manager's checked-out
dependency for the full license text.
