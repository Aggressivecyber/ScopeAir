# 电脑端使用方法

完成 [ARM 组件集成](ARM.md) 并确认仪器兼容后，示波器前口接开发板的 **USB** 口，开机后识别到匹配标识的设备时会自动进入 **Air + Output**，包含信号源写入权限。电脑保持原来的有线或无线连接，和开发板在同一个家庭局域网即可。

1. 平时在浏览器地址栏输入 `http://开发板的局域网IP/`，把其中的文字换成实际地址。若使用自动分配地址，也可以试 `http://设备名.local/`。
2. 首次使用或不确定地址时，双击项目里的 [ScopeAir.cmd](../ScopeAir.cmd)。它先确认设备编号、固件、IP 和网页内容，再用默认浏览器打开核对过的数字地址。这个脚本不会切换网络，也不启动常驻服务。
3. 使用 Python 时直接运行下方命令，无需先打开网页或双击脚本。网页和脚本一次用一个，避免争用。用完关闭页面或退出脚本即可。在示波器上选 **ScopeAir Stop** 可停止发送。`ScopeAir-Disconnect.cmd` 只显示提示。**停止发送不会关闭已开启的信号源。**

**仅在可信局域网使用。**这里用明文 HTTP，设备编号用于防止连错板，不能防止冒充。没有单独的网页登录，局域网内其他设备也可能访问。要降低权限，先按 F5 等待停止，再选 F2 View 只看屏幕，或 F3 Control 仅控制示波器测量。F5 会取消本次开机的自动连接，F4 可手动启用 Air + Output。

从项目根目录打开 PowerShell。Python 3.10 或更高版本，客户端只需标准库。启动脚本与 Python 共用烧录时生成的 `private/site.h`，请在本机保留这份配置，不要随源码发布。

```powershell
python.exe -B pc/air.py --help
```

## 地址变化或打不开网页时

先运行只读检查。成功时会显示开发板当前的数字地址，`static` 表示固定地址，`dhcp` 表示由路由器分配。

```powershell
.\ScopeAir.cmd --check
```

脚本默认先检查配置的固定地址。首次核对失败才解析 `SCOPE_NAME` 对应的 `.local` 名称。配置中 `SCOPE_HOST` 为 0 时只使用自动分配的地址，默认直接解析设备名。脚本不会扫描网段。同名地址不唯一、解析到其他网段或设备标识不符时停止。若 Windows 或 Clash 无法正确解析 `.local`，可从路由器查看开发板的实际地址并手动输入。

```powershell
$board = Read-Host '输入路由器显示的开发板 IPv4 地址'
.\ScopeAir.cmd --check --host $board
python.exe -B pc/air.py --host $board status
```

指定 `--host` 后只检查该地址。支持配置中的私有 IPv4 网段（RFC 1918，掩码 /24，排除网络地址、广播地址和网关）或设备的 `.local` 名称，端口固定为 80。Python 和启动脚本的检查请求直接连接数字 IP，不读取系统 HTTP 代理，不跟随重定向。浏览器仍使用自身的代理设置，系统级隧道也可能影响流量。若检查通过而网页不通，先核对浏览器能否直连该局域网 IP。

## 看屏幕

网页能持续显示原屏、保存当前画面。F3 和 F4 模式下还能使用采集键、旋钮、读数和波形。参见[网页控制台](CONSOLE.md)。网页在收长波形时会优先传数据。

```powershell
python.exe -B pc/air.py status
python.exe -B pc/air.py screen
python.exe -B pc/air.py speed screen -n 90
```

最后一条按不同画面序号计数。一个新序号可以和上一张看起来一样。跳过的序号单独计数，不能据此证明每次触发都已上传。重启或长时间不刷新会中止测速。

## 查状态、改一项再回读

```powershell
python.exe -B pc/air.py read
python.exe -B pc/air.py query ':TRIG:EDGE:SOUR?'
python.exe -B pc/air.py query ':TIM:SCAL?'
```

下面的例子会改变仪器设置。先记下原来的值。触发斜率在此版本上用 RISIng 或 FALLing，NEGative 在虚拟机上会保持原值。Hantek 可能把给定数值调到附近合法档位，始终以读回为准。

```powershell
python.exe -B pc/air.py set ':TIM:SCAL 0.0002' ':TIM:SCAL?'
python.exe -B pc/air.py set ':CHAN1:SCAL 0.5' ':CHAN1:SCAL?'
python.exe -B pc/air.py set ':TRIG:EDGE:SLOP FALLing' ':TRIG:EDGE:SLOP?'
python.exe -B pc/air.py turn TBASE 1
python.exe -B pc/air.py key RUN
```

旋钮支持 `TBASE CH1SCALE CH2SCALE HPOS CH1POS CH2POS LEVEL`。方向 -1、0、1 对应反向一格、按下、正向一格。按键支持 `TRIGGER ACQUIRE DISPLAY HORIZONTAL DECODE CH1 CH2 MATH MEASURE AUTO SINGLE RUN FORCE CURSOR`。按键只确认事件已送出，实体状态要看画面或重新查询。RUN 是切换键，失去回执后不要再按一次来猜。

## 先选合适的数据

**只需要读数。** 在面板开启测量并选好项目后，以下步骤只读已有结果。输出文件为 values.csv，空单元格表示该项未开启或无效。一次取回同一帧的多个值，避免单项反复查询。

```powershell
python.exe -B pc/air.py measure
python.exe -B pc/air.py speed meter -n 36
python.exe -B pc/air.py log meter -n 600
```

要主动配置测量，可在网页点击“开启测量并连续读数”。命令行也可以先用 `set ':MEAS:ENAB ON' ':MEAS:ENAB?'`，再用 `measure --items basic`。这会开启测量并增加常用项目，包括频率、周期、平均值、最大值、最小值、峰峰值、有效值。选 `all` 增加更多项目，停止电脑记录后设置仍保留。若显示等待，先让仪器完成至少一次有效测量。

**深存储下看波形轮廓。** 只取显示窗口内的点，不要求降低当前深度。

```powershell
python.exe -B pc/air.py trace
python.exe -B pc/air.py trace --timed
python.exe -B pc/air.py speed trace -n 10
```

- `trace.csv` 保存点序号、各通道显示码和折算的电压。原始显示包另存为 display-packets.bin，详情在 trace.json。
- 每个启用的通道固定 3850 点。显示点有可能经过抽取、插值或混叠。深存储时数据头给出的 ADC 采样率会远高于显示点更新率，不能直接拿来当横坐标。
- `--timed` 检查主时基、关闭缩放的状态和读前读后的一致性，按模拟机测得的每格 250 个显示点估算从首点算起的时间。时间列不是硬件时间戳。缺包、通道掩码不支持或位置不连续会报错。
- 核对窄脉冲、毛刺、触发位置和科学测量时使用下方完整记录，另行验证时间参照、探头倍率和 ADC 行为。

**完整波形。** 先在仪器上设置采集深度和触发。需要某一次触发时先等 SINGLE 完成，确认屏幕已经停在目标事件。采集状态、自动触发或手动改设置都可能使两次读取内容不同。

```powershell
python.exe -B pc/air.py wave
python.exe -B pc/air.py wave --burst 4
python.exe -B pc/air.py wave --long --progressive
python.exe -B pc/air.py log wave -n 120 --group 4
```

| 参数 | 适用范围 | 输出 |
|---|---|---|
| wave | 4K 或 40K | 原始文件和带校验的 capture.json |
| wave --burst 4 | 仅 4K，每次 2 至 4 条 | 共享一次准备，完成时间为仪器本机相对值 |
| wave --long | 最长 8,000,128 字节 | 每页最多 524,288 字节，进度显示当前累计字节数。默认只在全部到齐后保存 |
| wave --long --progressive | 需要尽早处理首批原始点 | 逐页写入 wave-001.part 和 progress.json。数据全部到齐且复核成功后才改为 .bin |
| wave --direct | 同样的长记录，实验通路 | 从本机 SCPI 接口分组读取。未证实比默认方案快 |
| log wave | 4K 或 40K，分组仅 4K | waves.bin 顺序追加，index.jsonl 逐条写入位置、时间、设置与校验。session.json 标明是否完成 |

命令不会自动缩小存储深度。远程修改存储深度后，第一次取波形在仪器端保留最多约 6 秒的等待，降低读到旧数据的概率。它不判断真实触发是否完成，也检测不到刚用实体旋钮做的全部变更。批量完成时间、电脑接收 UTC 和触发时间含义不同。不同完整记录之间不保证连续。批量能减少控制请求，速度受仪器取数过程限制。

所有电脑采集均输出到项目下 `captures\日期_时间_微秒\`。日志可用 Ctrl+C 停止，保留先前已写入的记录。没有断线自动重发。把下面的文件名替换为程序实际输出的路径。

```powershell
python.exe -B tools/export_wave.py '.\captures\本次目录\wave-001.bin' --info
python.exe -B tools/export_wave.py '.\captures\本次目录\wave-001.bin'
python.exe -B tools/export_wave.py '.\captures\本次日志目录' --record 3
python.exe -B tools/export_wave.py '.\captures\中断日志目录' --record 3 --allow-partial
```

完整波形 CSV 从第一个记录点起算，不推断触发零点。每通道每 2000 点为一块，按通道轮流出现。以有符号字节读取，扣除偏移，并按每格 25 码乘以电压档位还原。长记录 CSV 可能很大，先检查文件信息和磁盘空间。

## Python 与旧脚本

在项目根目录启动 Python 后可以这样读。默认 `Scope()` 会在第一次请求时核对板子。也可以把开发板 IP 或设备的 `.local` 名称作为字符串传给 `Scope(host=地址)`。确认后本次连接只用同一个数字 IP，每次响应都检查设备编号。中途断线或地址变化时，先核对仪器状态，再新建 `Scope()`，不要盲目重发命令。

```python
import sys
sys.path.insert(0, 'pc')
from scopeair import Scope

scope = Scope()
print(scope.status()['ip'])
print(scope.batch(':RUN?', ':TIM:SCAL?', ':ACQ:POIN?'))
values = scope.measure()
trace = scope.trace()
print(trace.info)
print({key: len(points) for key, points in trace.codes().items()})
```

- 每批最多 12 条命令，ASCII 文本及换行合计最多 472 字节，单条最多 255 字节。使用独立参数，不在字符串里用分号连接。返回同样顺序的字节串列表，空结果通常对应设置命令。二进制波形查询须单独发送。
- `scope.write_verify(设置, 查询)` 将两条命令一起发送并返回仪器的实际回复，不会把“收到回复”当成“已经达到目标值”。若批次在中途失败，前面已经执行的命令可能生效。不要自动重试。
- `scope.watch(previous)` 返回状态和新画面。把上次状态作为下一次输入，画面序号相同就不重复下载。每个画面都能独立解码，跳帧无需重放。
- `scope.record(on_page=处理函数)` 让分析程序提前收到每一页。函数参数是本页字节偏移、整条记录字节数和本页只读字节串。仅偏移 0 的首页带有 128 字节头。双通道首页有每路 262,000 个配对完整的点，末尾还可能有下一个数据块的一部分，须与下页拼起来。回调内不要再向仪器发命令。收到一页可以用来预览，整条记录以最终结果为准。
- `scope.capture()`、`scope.burst(4)`、`scope.record(callback)` 分别取短记录、多条短记录、分页深存储。回调参数是已收字节数和总字节数。
- 对原 `pc-usbtmc/dso_link.py` 那组只读脚本，把本项目 pc 目录加入 Python 搜索路径，将导入换成 `from air_link import instrument`，仍可用 `with instrument() as dev`、`dev.query(命令)` 和 `dev.version`。需要字节级 USBTMC 控制传输的上位机不能直接套用。
- 需要本机 SCPI 套接字时，手动运行 `python.exe -B pc/scpi_socket.py`，连接 `TCPIP0::127.0.0.1::5025::SOCKET`，用 LF 结尾，Ctrl+C 退出。它只监听本机，其他本机程序也能访问。一次一条 ASCII 命令，设置无回复。普通二进制查询保留汉泰的原始包格式，扩展命令 `:AIR:WAVE?` 和 `:AIR:BURST? 4` 使用 IEEE 定长块，`:AIR:MEAS?` 返回 JSON。没有 VISA 发现、USBTMC 中断端点或文件上传功能。

## 第一次异常留档

如果要记录偶发越界或连续触及同一 ADC 端点的采样值，可使用[事件留档示例](EVENTS.md)。程序按指定次数读取短记录，命中后保存原始波形、随后取得的画面和设置。三者在不同时间读取，不能据此判断它们来自同一触发。

## 保存和恢复常用档位

用面板 F3 开启普通控制，先退出缩放，选择主时基、边沿触发和正常或自动扫描。保持同一个控制客户端。先保存，想恢复时先看差异，再决定是否应用。把下面的路径换成本机刚保存的文件。

```powershell
python.exe -B pc/air.py preset save
python.exe -B pc/air.py preset compare '.\captures\本次目录\settings.json'
python.exe -B pc/air.py preset apply '.\captures\本次目录\settings.json'
```

- save 和 compare 只查仪器，分别在电脑上生成 settings.json 和 difference.json。19 项含两个探头倍率，只核对倍率，不会替你更改。倍率不符时停止恢复。只用自己在本机保存的设置。文件中的校验可查出误改，不能证明来源可信。
- apply 会改动仪器。它检查本机备份对应的设备、运行版本与当前会话，先保存 before.json，再逐条回读并记入 apply.json。结束时再取 19 项生成 after.json，检查量程和触发等联动变化。它只恢复列出的通道、时基和边沿触发设置，不主动切换运行状态、存储深度、信号源或校准。预设操作和 `verify_live.py control`、`verify_live.py source` 需要从自己已核对的备份中取得 `private/cache_system.inf` 来核对仪器序列号。文件缺失时检查会停止。该文件只保存在本机，请勿公开。
- 断线、回读不符或授权发生变化时中止。部分修改可能已生效。检查 apply.json、实体面板和重新比较的结果，程序不会自动重发。即使每条都已确认，若最后有 remaining 项，仍未完整恢复。离线测试见[预设回归](../tests/preset_test.py)。

## 从已有的本机 SCPI 程序取数据

启动上文的本机服务后，用一个客户端串行发送请求。额外的数据查询如下。二进制块为井号、一位十进制位数、相应位数的负载长度、恰好该长度的字节和一个 LF。按长度读，负载中也可能含有换行。设置失败或结果不明会返回错误并断开，先核实仪器情况。

| 命令 | 返回内容 |
|---|---|
| `:AIR:SCREEN?` | 800 × 480 的 PNG 图片 |
| `:AIR:TRACE?` | 按顺序拼接的汉泰显示数据包，非全存储数据 |
| `:AIR:WAVE?` | 组装完成的一份短记录 |
| `:AIR:BURST? 4` | 4K 档下最多四条记录的批次 |
| `:AIR:DEEP?` | 等到最后一页再返回整条深存储记录。给客户端留足数分钟超时，需要提前处理首页时用 Python 回调 |
| `:AIR:MEAS?` | 一行 JSON，读取已经开启的测量项 |

## 发现数据不对时

先记录当时的时基、运行状态、存储深度、触发模式和所用软件版本。保留当天的 link-check.json、speed.json、session.json 及原始波形。看无线板的重启原因、上次发送阶段、传输错误计数和帧年龄。若画面不更新或反复蜂鸣，先停止发送，检查线和供电。不要用设置命令反复试连接。
