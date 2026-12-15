# ScopeAir

一根前置 USB 数据线，让汉泰 DSO2D15 在局域网里传屏、调旋钮、读原始波形。ESP32-S3 直接提供中文网页，电脑和手机都能打开。

**ScopeAir 0.8.0** · A front USB to Wi-Fi bridge for the Hantek DSO2D15, with a browser console and a Python client.

![ScopeAir 中文控制台，屏幕为合成的双通道示例](docs/console.png)

[手机布局](docs/mobile.png) · [实测数据](docs/PERFORMANCE.md) · [电脑端用法](docs/CLIENT.md) · [离线测试](docs/TESTING.md) · [示波器端集成](docs/ARM.md)

上图标有 DEMO，波形由测试程序生成。正常使用时，左侧直接显示仪器的 800 × 480 原屏。

## 能做什么

- 用鼠标滚轮、拖动或点按旋钮来调时基、位置、触发电平和通道档位。常用采集键就在手边。
- 保存 PNG，读取测量结果、显示点或原始采样点。读取长记录时提示画面暂停，避免将旧画面当成最新数据。
- 从 Python 发 SCPI 指令、连续记录、比较设置、[留档第一次越界波形](docs/EVENTS.md)，或[用 NumPy 边收边算](docs/NUMPY.md)。可选的本机 SCPI 适配器只在手动启动后运行。

在一台已适配的 DSO2D15 上，60 秒收到 201 个画面，没跳过序号。双通道每路 4,000 点，批量模式每秒取回约 1.22 条记录。仪器内部的采样率、传屏帧率和取回记录的速度是三个不同的数。相邻记录可能重复，记录间也可能漏掉触发。

## 先试页面

Python 3.10 及以上版本，在仓库根目录运行以下两条命令。第一条做离线检查，第二条生成本地网页。打开终端打印的 HTML 路径就能查看布局。演示数据固定，写入不会发到设备。

```sh
python -B tools/check_offline.py
python -B tests/ui_browser.py --preview
```

## 接线与前提

```text
DSO2D15 前置 USB-A ── 数据线 ── ESP32-S3 原生 USB ── 2.4 GHz Wi-Fi ── 局域网
    ARM 发送端                    虚拟 U 盘和网页                   浏览器 / Python
```

**原厂示波器单独插板不能自动传屏。** 仪器需要兼容的 [dsomod](https://github.com/smhgzll/hantek_dso2000_custom_firmware/tree/v0.11.0) 环境、ScopeAir ARM 组件和经过核验的启动集成。参考机使用 250418 应用接口。本项目只验证过一台 DSO2D15 与一块双 Type-C 的 ESP32-S3 N16R8。

本仓库提供两端源码与组件构建工具。它不含可直接给仪器升级的 UPK、厂商程序、设备备份或校准数据。ARM 压缩包不能直接放进升级菜单。开始集成前请阅读 [ARM 组件说明](docs/ARM.md)，先在独立环境检查兼容性和恢复路径。

**仅在可信局域网使用。** 网页用明文 HTTP，默认没有账号或口令。配对标识用来防止接错板。处于同一子网的其他主机也可能发送控制指令，包括改变信号源输出。不要做公网端口映射。

## 构建与配网

1. 安装 Python、PlatformIO Core、GNU Arm Embedded GCC。选择可控的 IPv4 私有 /24 网络。下面的网关和地址是示例，固定地址要避开 DHCP 地址池及已有设备。希望交给路由器分配时改用 `--host dhcp`。
2. 下列命令会创建本机专用的 `private/site.h`，然后分别构建 ESP32 和 ARM 组件。两端和电脑客户端都要使用同一份配置，保留在本机。编译时无需 Wi-Fi 密码。
3. 先核对板型、Flash、PSRAM 和原程序备份，再将开发板单独通过 COM 口接电脑。将 `COMx` 换成实际端口。烧录命令会替换板上程序。配网工具需要 pyserial 和 Tk，密码在本机窗口输入，通过串口发送到板上。当前版本的板载 NVS 没有启用加密。
4. 配好网后断开 COM。已完成仪器端集成的用户，将示波器前口接板上标有 **USB** 的原生接口，只留这根线。打开板子的局域网 IP 或 [scopeair.local](http://scopeair.local/)。也可在 Windows 双击 [ScopeAir.cmd](ScopeAir.cmd)，它只核对设备并打开浏览器。

```sh
python -B tools/configure.py --gateway 10.20.30.1 --host 10.20.30.32
pio run -e front
python -B tools/build_scope.py
```

以下命令仅用于已确认型号、端口与备份的开发板。

```sh
python -m pip install pyserial
pio run -e front -t upload --upload-port COMx
python -B tools/provision.py --port COMx
python -B tools/provision.py --port COMx --info
```

网页优先使用本机 MiSans，缺少时由系统中文字体接替。需要在本地固件内嵌字体时，见[字体与网页构建](docs/CONSOLE.md)。

## 开机权限

参考机识别到配套开发板后自动进入 **Air + Output**。授权本身不发送输出开关指令，仪器可能保留上次状态。接入电路前核对实物输出。

| 系统菜单 | 作用 |
| --- | --- |
| F2 · ScopeAir View | 只看屏幕 |
| F3 · ScopeAir Control | 允许测量控制和波形读取，可查信号源状态 |
| F4 · Air + Output | 增加信号源写入权限 |
| F5 · ScopeAir Stop | 停止桥接，抑制本次开机的自动连接 |

切换模式前先按 F5，等桥接停止。关网页、断网或按 F5 都不会关闭已开启的物理输出。

## 许可

ScopeAir 源码采用 [GNU GPL 第 2 版或任意更高版本](LICENSE)（`GPL-2.0-or-later`）。命令表来源、依赖与字体见[第三方说明](THIRD_PARTY_NOTICES.md)。本项目由社区独立开发，与汉泰及小米没有隶属关系。
