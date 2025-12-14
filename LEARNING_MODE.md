# Learning Mode (学习模式)

## 概述

学习模式是 WDS (Wireless Display Software) 的一个调试和分析功能，用于捕获和分析 Wi-Fi Display 会话期间交换的所有 RTSP 消息。这对于协议学习、调试和问题诊断非常有用。

## 功能特性

- **消息捕获**: 自动捕获所有发送和接收的 RTSP 消息
- **时间戳记录**: 为每条消息记录精确的时间戳
- **消息分析**: 自动解析消息类型、CSeq、状态码等信息
- **文件输出**: 可选择将捕获的消息保存到文件
- **会话报告**: 生成详细的会话分析报告

## 使用方法

### Sink 应用

```bash
# 启用学习模式（仅输出到控制台）
./sink/sink-test --learning-mode

# 启用学习模式并保存到文件
./sink/sink-test --learning-mode --learning-mode-file=/tmp/wfd_session.log

# 使用短选项
./sink/sink-test -l --learning-mode-file=/tmp/wfd_session.log
```

### Source 应用

```bash
# 启用学习模式（仅输出到控制台）
./desktop_source/desktop_source --learning-mode

# 启用学习模式并保存到文件
./desktop_source/desktop_source --learning-mode --learning-mode-file=/tmp/wfd_session.log

# 使用短选项
./desktop_source/desktop_source -l --learning-mode-file=/tmp/wfd_session.log
```

## 输出格式

### 控制台输出

学习模式启用后，会在控制台输出简要的消息记录信息：

```
Learning Mode: Sent OPTIONS message (CSeq: 1)
Learning Mode: Received REPLY message (CSeq: 1)
```

### 文件输出

如果指定了输出文件，会保存完整的消息内容：

```
========================================
WFD Learning Mode Session
Started: 2024-01-15 14:30:25
Peer: 192.168.1.100
========================================

[14:30:25.123] >>> SENT
Peer: 192.168.1.100
OPTIONS * RTSP/1.0
CSeq: 1
...

[14:30:25.456] <<< RECEIVED
Peer: 192.168.1.100
RTSP/1.0 200 OK
CSeq: 1
...
```

## API 使用

### C++ API

```cpp
#include "mirac_network/learning_mode.h"

// 创建学习模式实例
wds::LearningMode learning_mode;

// 启用学习模式
learning_mode.Enable("/path/to/output.log", "192.168.1.100");

// 记录消息
learning_mode.RecordSentMessage(rtsp_message, peer_address);
learning_mode.RecordReceivedMessage(rtsp_message, peer_address);

// 生成报告
std::string report = learning_mode.GenerateReport();
std::cout << report << std::endl;

// 保存到文件
learning_mode.SaveToFile("/path/to/report.txt");

// 禁用学习模式
learning_mode.Disable();
```

## 分析报告

学习模式可以生成包含以下信息的分析报告：

- 会话统计信息（总消息数、持续时间）
- 消息方向统计（发送/接收）
- 消息类型统计（OPTIONS, SETUP, PLAY 等）
- 消息时间线
- 原始消息内容

## 注意事项

1. 学习模式会增加少量性能开销
2. 长时间会话可能会产生大量日志数据
3. 建议在调试或学习时使用，生产环境可禁用
4. 文件输出会追加到指定文件，不会覆盖现有内容

## 示例场景

### 调试连接问题

```bash
# 启动 sink 并启用学习模式
./sink/sink-test --learning-mode --learning-mode-file=/tmp/debug.log

# 尝试连接，然后查看日志文件
cat /tmp/debug.log
```

### 协议学习

```bash
# 启用学习模式，观察 RTSP 消息交换
./desktop_source/desktop_source --learning-mode

# 执行正常的连接和播放操作
# 所有 RTSP 消息都会被记录和分析
```

## 技术细节

学习模式在以下位置捕获消息：

1. **发送消息**: 在 `MiracBroker::SendRTSPData()` 中捕获
2. **接收消息**: 在 `MiracBroker::receive_cb()` 中捕获

消息解析包括：
- RTSP 方法提取（OPTIONS, SETUP, PLAY 等）
- CSeq 序列号提取
- 状态码提取（对于回复消息）
- 消息方向标识（发送/接收）

## 未来改进

- [ ] 支持消息过滤（按类型、CSeq 等）
- [ ] 支持消息搜索和统计
- [ ] 图形化分析界面
- [ ] 导出为常见格式（JSON, XML）
- [ ] 性能指标分析
