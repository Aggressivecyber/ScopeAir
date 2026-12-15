# 用 NumPy 边收边算

一份双通道、每路四百万点的完整记录有 8,000,128 字节。第一页传来时已经有每路 262,000 个完整配对的点。可以先算这一段的峰峰值，或筛查是否越界，再等整份记录核验完成。

需要 [NumPy](https://numpy.org/)。不分析波形时无需安装。从仓库根目录可以先用模拟数据运行，下面的命令不会连接仪器。

```sh
python -m pip install numpy
python -B examples/check_numpy.py --timing
```

计时只覆盖电脑内存中的数据处理，不含获取波形、Wi-Fi 或写盘。脚本检查 25 组模拟数据、14 种错误，再生成一份双通道 4M 记录。完整记录需要 16 页。测试会检查每段能否顺序拼回整份数组，以及电压与 CSV 通路是否一致。它还把模拟数据包交给实际的 `Scope.record`，验证第二页校验和错误或混入其他采集数据时，回调收不到错误的样本。测试使用内存里的模拟接口。

## 已有采集记录

```python
from pathlib import Path
import sys
sys.path[:0] = ['pc', 'examples']
from stream import read_stream
from numpy_wave import from_bytes

folder = Path(input('已完成的 log wave 目录 '))
for entry, raw in read_stream(folder):
    data = from_bytes(raw)
    for ch in data.channels:
        v = data.volts(ch)
        print(entry['number'], ch, data.count, float(v.max() - v.min()))
```

`read_stream` 会根据记录索引检查每条长度和摘要。单条完整 Quick Fetch 二进制可直接用 `from_bytes(Path(...).read_bytes())`。不能把整个多条记录文件、截图或显示点当成一条波形。

## 连接到仪器

先设置好通道和深度，关闭其他采集客户端。下面的操作会请求一条完整记录，可能短暂占用示波器采集。程序不发送设置命令。

```python
import sys
sys.path[:0] = ['pc', 'examples']
from scopeair import Scope
from numpy_wave import read_pages

def report(part):
    for ch in part.channels:
        v = part.volts(ch)
        print('暂存', ch, part.first, part.count, float(v.max() - v.min()))

record = read_pages(Scope(), report)
print('校验完成', record.channels, record.count, record.rate)
```

回调在接收线程内同步执行，只做快速计算。不要在回调里给仪器发命令。每次回调只给出新到且按通道配对完整的点。若中途断线、顺序错乱或最终字节不一致，函数抛出异常。仅在函数成功返回后使用整条记录的结果。

- 4 k 和 40 k 短记录也可用 `from_bytes(Scope().capture())`。
- `data.codes(ch)` 是只读、共享原始内存的二维有符号字节视图，每行 2,000 点。不同通道交错存放，展开时可能需要复制。
- `data.volts(ch)` 先转浮点再减偏移，避免 8 位回绕。`data.seconds()` 从记录首点计时。它们会分配新数组。
