# nor-box
以下是为 RK3576 多模态 AI 边缘分析盒（C++ 项目） 编写的详细开发文档。

---

RK3576 多模态 AI 边缘分析盒 开发文档

版本：1.0
日期：2026-06-14
适用范围：RK3576 平台，C++ 17，CMake 构建
关联产品：智能 NVR 2.0 边缘分析盒

---

目录

1. 项目概述
2. 系统架构
3. 硬件需求
4. 软件依赖
5. 工程结构
6. 核心模块设计
   · 6.1 视频接入与解码管线
   · 6.2 NPU 推理抽象层
   · 6.3 目标检测与属性提取
   · 6.4 CLIP 跨模态编码器
   · 6.5 向量检索引擎
   · 6.6 视觉语言模型（VLM）
   · 6.7 事件数据库与元数据管理
   · 6.8 Web 服务与 API
   · 6.9 NPU 管理调度
7. 多线程架构
8. 配置文件说明
9. 构建与部署
10. 运行与测试
11. 性能优化建议
12. 常见问题与调试
13. 附录

---

1. 项目概述

本软件是一个基于瑞芯微 RK3576 平台的嵌入式多模态视频分析系统，专为 B 端安防场景设计。它能够同时接入 8 路 1080P 网络摄像头，实时进行目标检测、属性提取、跨模态检索（以文搜图/以图搜图），并利用轻量级视觉语言模型（VLM）生成事件描述和自然语言查询结果。系统完全本地运行，保障数据隐私，并提供 Web 界面与 RESTful API 供上级平台集成。

核心功能：

· 8 路 H.265/H.264 RTSP 流硬解码与 7 天循环录像
· 基于 YOLOv8n 的实时人/车/物检测与属性提取（颜色、背包等）
· CLIP 模型驱动的文本/图片跨模态视频片段检索
· MiniCPM-V-2 VLM 实现复杂语义理解与事件描述生成
· 本地 SQLite 事件存储 + Faiss 向量索引
· 内置 Web 管理界面与开放 API

---

2. 系统架构

```text
┌─────────────────────────────────────────────────────────────┐
│                     Web UI / REST API                       │
├─────────────────────────────────────────────────────────────┤
│                     调度层（Main Loop）                     │
├───────┬───────┬───────┬───────┬───────┬───────┬────────────┤
│Camera │Camera │Detect │VLM    │Retrie-│Event  │WebThread   │
│Thread │Thread │Thread │Thread │ver    │Log    │            │
│1..8   │Queue  │(NPU)  │(NPU)  │Thread │Thread │            │
├───────┴───────┴───────┴───────┴───────┴───────┴────────────┤
│                     NPU Manager (mutex)                     │
├─────────────────────────────────────────────────────────────┤
│              RK3576 Hardware (NPU, MPP, ISP...)             │
└─────────────────────────────────────────────────────────────┘
```

数据流说明：

1. 每个摄像头线程通过 GStreamer 拉流、硬解码、抽帧，将 BGR 图像帧压入共享队列。
2. 检测线程从队列取帧，调用 NPU 运行 YOLOv8n，生成检测目标。对每个目标裁剪 ROI、提取颜色属性、存储事件、计算 CLIP 图像特征并加入向量索引。
3. 检索线程常驻 Faiss 索引，等待 Web 层发来的查询向量，返回 Top-K 结果。
4. VLM 线程按需加载模型，处理复杂查询或事件描述，用完释放 NPU。
5. Web 线程处理 HTTP 请求，与检索、事件数据库、视频录像存储交互。
6. 日志线程定期清理过期录像和向量。

---

3. 硬件需求

组件 规格
主控芯片 Rockchip RK3576
内存 ≥ 4 GB LPDDR4x
存储 64 GB eMMC（系统）+ 256 GB NVMe SSD（录像与数据）
网络 千兆以太网 x1，可选 Wi-Fi 5
显示 HDMI 2.0（调试用）
音频 USB 麦克风或 I2S（可选）
散热 主动散热风扇 + 散热片

---

4. 软件依赖

4.1 板端系统

· Debian 11 (Kernel 5.10) 或官方 Ubuntu 20.04
· Rockchip MPP 库 (提供硬件编解码)
· GStreamer 1.18+ 含 plugins-base/good/bad/ugly 及 rk 插件
· OpenCV 4.5+ (C++ 接口)
· Faiss 1.7+ (C++ 库)
· SQLite3
· Crow (或 cpp-httplib) – header-only HTTP 框架
· NLohmann JSON – C++ JSON 解析
· CMake 3.14+
· g++ 9+ (C++17)

4.2 PC 端（模型转换用）

· Python 3.9
· RKNN-Toolkit2 ≥ 2.0
· ONNX, PyTorch (用于导出模型)

---

5. 工程结构

```
nvr-box/
├── CMakeLists.txt
├── 3rdparty/
│   ├── rknn_api/               # RKNN C API 头文件和 so 文件
│   ├── faiss/                  # 预编译 faiss 库
│   ├── crow/                   # crow_all.h
│   └── json/                   # json.hpp (nlohmann)
├── include/
│   ├── camera_pipeline.h
│   ├── detector.h
│   ├── clip_encoder.h
│   ├── vlm.h
│   ├── retriever.h
│   ├── event_db.h
│   ├── npu_manager.h
│   └── web_server.h
├── src/
│   ├── main.cpp
│   ├── camera_pipeline.cpp
│   ├── detector.cpp
│   ├── clip_encoder.cpp
│   ├── vlm.cpp
│   ├── retriever.cpp
│   ├── event_db.cpp
│   ├── npu_manager.cpp
│   └── web_server.cpp
├── models/
│   ├── yolov8n.rknn
│   ├── mobileclip_s2_img.rknn
│   ├── mobileclip_s2_txt.rknn
│   └── minicpm-v2.rknn
├── config/
│   └── config.json
└── web/
    ├── index.html
    └── static/
```

---

6. 核心模块设计

6.1 视频接入与解码管线

类 CameraPipeline
职责：管理一个 RTSP 流的接入、硬解码、抽帧和录像存储。每个实例运行在独立线程中。

```cpp
class CameraPipeline {
public:
    CameraPipeline(int cam_id, const std::string& rtsp_url, 
                   std::shared_ptr<FrameQueue> queue);
    ~CameraPipeline();
    void Start();
    void Stop();
    // 录像文件管理（循环覆盖）
    void RotateRecording();
private:
    GstElement* pipeline_;
    int cam_id_;
    std::string rtsp_url_;
    std::shared_ptr<FrameQueue> frame_queue_;
    std::thread recording_thread_;
    // ...
};
```

GStreamer 管线构造（核心伪代码）：

```cpp
pipeline = gst_pipeline_new(nullptr);
rtspsrc = gst_element_factory_make("rtspsrc", "source");
depay = gst_element_factory_make("rtph265depay", "depay");
parse = gst_element_factory_make("h265parse", "parser");
decoder = gst_element_factory_make("mppvideodec", "decoder");
rate = gst_element_factory_make("videorate", "rate");
sink = gst_element_factory_make("appsink", "appsink");
```

appsink 回调：

```cpp
static GstFlowReturn on_new_sample(GstAppSink* sink, gpointer user_data) {
    auto* self = static_cast<CameraPipeline*>(user_data);
    GstSample* sample = gst_app_sink_pull_sample(sink);
    GstBuffer* buf = gst_sample_get_buffer(sample);
    // 映射内存，构造 cv::Mat，压入共享队列
    GstMapInfo map;
    gst_buffer_map(buf, &map, GST_MAP_READ);
    cv::Mat frame(height, width, CV_8UC3, map.data);
    self->frame_queue_->push(frame.clone());
    gst_buffer_unmap(buf, &map);
    gst_sample_unref(sample);
    return GST_FLOW_OK;
}
```

录像存储：
使用独立分支：mppvideodec ! h265parse ! mp4mux ! filesink，按小时生成文件（如 cam1_20260614_15.mp4），超过 7 天的文件自动删除。

---

6.2 NPU 推理抽象层

类 RKNNInference（基础类）
封装 RKNN C API，提供模型加载/卸载、输入/输出 tensor 分配、同步推理接口。派生类只需实现预处理和后处理。

```cpp
class RKNNInference {
public:
    explicit RKNNInference(const std::string& model_path);
    virtual ~RKNNInference();
    bool Init();
    void Release();
    int Run(const std::vector<rknn_input>& inputs, 
            std::vector<rknn_output>& outputs);
protected:
    rknn_context ctx_;
    bool initialized_ = false;
};
```

关键实现：

· Init() 中调用 rknn_init()，查询输入/输出 tensor 属性并分配内存。
· Run() 内部加锁（同一模型实例可被多线程访问时的互斥），调用 rknn_run()。
· 析构时调用 rknn_destroy()。

---

6.3 目标检测与属性提取

类 Detector（继承 RKNNInference）

```cpp
struct Detection {
    cv::Rect box;
    int class_id;      // 0:person, 1:car, 2:backpack...
    float confidence;
    std::string color; // "red", "black"...
    bool has_hat;
    bool has_backpack;
};

class Detector : public RKNNInference {
public:
    std::vector<Detection> Detect(const cv::Mat& bgr_frame);
private:
    cv::Mat Preprocess(const cv::Mat& frame);  // letterbox resize, BGR->RGB, /255
    void Postprocess(const std::vector<float>& data, 
                     std::vector<Detection>& dets);
    std::string ExtractDominantColor(const cv::Mat& roi);
};
```

预处理规范：

· 输入尺寸：640x640，letterbox 填充 114
· 数据排布：NHWC (1,640,640,3)，类型 float32
· 归一化：除以 255，或按官方 YOLOv8 需求（可能为 mean/std 归一化）

后处理：

· RKNN 输出 shape [1, 84, 8400]，解析为 [cx, cy, w, h, obj, cls0...cls79]
· NMS 阈值 0.45，置信度阈值 0.25
· 对每个检测框，提取其 ROI 的主色调（HSV 空间直方图）

颜色属性提取：

```cpp
std::string Detector::ExtractDominantColor(const cv::Mat& roi) {
    cv::Mat hsv;
    cv::cvtColor(roi, hsv, cv::COLOR_BGR2HSV);
    // 计算 H 通道直方图，映射到 11 种基本颜色词
    // ...
}
```

---

6.4 CLIP 跨模态编码器

分为 图像编码器 和 文本编码器，分别加载不同的 RKNN 模型，输出 256 维 L2 归一化向量。

```cpp
class CLIPImageEncoder : public RKNNInference {
public:
    std::vector<float> Encode(const cv::Mat& image);  // 输入 BGR
private:
    cv::Mat Preprocess(const cv::Mat& img);   // resize 224x224, normalize
};

class CLIPTextEncoder : public RKNNInference {
public:
    std::vector<float> Encode(const std::string& text);
private:
    std::vector<int> Tokenize(const std::string& text); // 简易 BPE tokenizer 或固定字典
};
```

预处理细节（MobileCLIP-S2）：

· 图像：resize 到 224x224，BGR→RGB，mean=[0.48145466,0.4578275,0.40821073] std=[0.26862954,0.26130258,0.27577711]
· 文本：转换为小写，分词，映射到词表 ID，序列长度 77，位置 0 填 49406（SOS），其余 padding 为 0

输出后处理： 向量 L2 归一化。

---

6.5 向量检索引擎

类 Retriever
维护一个 Faiss 内积索引（等价于余弦相似度），每个向量关联一个事件 ID。

```cpp
class Retriever {
public:
    Retriever(int dim = 256);
    void Add(const std::vector<float>& embedding, int event_id);
    // 返回 (event_id, score) 列表
    std::vector<std::pair<int, float>> Search(const std::vector<float>& query, 
                                              int topk = 20);
    void RemoveOlderThan(time_t timestamp); // 清理过期向量
private:
    faiss::IndexFlatIP index_;          // 实际存储向量的基础索引
    faiss::IndexIDMap id_map_;          // 包装后支持自定义 ID
    std::mutex mutex_;
    // 存储 event_id -> 时间戳的映射，用于定期清理
    std::unordered_map<int, time_t> time_map_;
};
```

清理策略： 每 10 分钟运行一次清理，移除 7 天前的向量及对应事件。

---

6.6 视觉语言模型（VLM）

类 VLM（继承 RKNNInference）
部署量化版 MiniCPM-V-2，支持图文多轮对话。

```cpp
class VLM : public RKNNInference {
public:
    std::string Ask(const cv::Mat& image, const std::string& prompt);
    void ResetContext(); // 清除对话历史
private:
    std::vector<int> BuildInput(const cv::Mat& image, const std::string& text);
    std::string DecodeOutput(const std::vector<float>& logits);
    // 内部维护 tokenizer 和解码逻辑
};
```

调用流程：

· 将图像 (CV_8UC3) 和文本转换为模型所需的 tokens（图像被分割为 patch 并映射为视觉 token）。
· 运行推理，得到输出 token IDs。
· 解码为 UTF-8 字符串。

NPU 占用： 此模型较大（INT8 量化后约 2~3 GB 内存？实际 2B 参数约 2GB），每次推理耗时 1.2~1.8 秒。仅在用户进行“复杂语义查询”或“事件描述生成”时调用，且需独占 NPU。

---

6.7 事件数据库与元数据管理

类 EventDB
基于 SQLite3，存储检测事件。

表结构：

```sql
CREATE TABLE events (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    camera_id INT NOT NULL,
    start_time INTEGER NOT NULL,  -- unix 毫秒
    end_time INTEGER,
    class TEXT NOT NULL,
    color TEXT,
    attributes TEXT,              -- JSON 字符串
    snapshot_path TEXT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);
```

主要接口：

```cpp
class EventDB {
public:
    int InsertEvent(int cam_id, int64_t start_ms, const std::string& cls,
                    const std::string& color, const std::string& attrs,
                    const std::string& snapshot_path);
    std::vector<Event> QueryByCameraTime(int cam_id, int64_t start, int64_t end);
    std::vector<Event> QueryByID(const std::vector<int>& ids);
    void DeleteOlderThan(time_t ts);
};
```

---

6.8 Web 服务与 API

类 WebServer（使用 Crow 库）
提供本地 Web 管理页面和 REST API。

主要 API 端点：

方法 路径 功能
POST /search 文本/图片检索
GET /video/{cam}/{ts} 获取某摄像头某时刻附近的视频片段（m3u8或mp4）
GET /events 分页查询最近事件
GET /snapshot/{id} 获取事件截图
POST /ask 对指定图像提问（调用VLM）
GET /status 系统状态（NPU占用率、磁盘空间、活跃流）

检索请求与响应示例：

```json
POST /search
{
  "query": "穿红色外套背黑色双肩包的男人",
  "type": "text",          // "text" or "image" (base64)
  "topk": 10
}

Response:
{
  "results": [
    {
      "camera_id": 3,
      "timestamp": 1718371200000,
      "score": 0.92,
      "snapshot_url": "/snapshot/4521",
      "video_url": "/video/3/1718371200000"
    },
    ...
  ]
}
```

Web 界面： 提供单页应用，支持搜索框、时间轴、视频播放器（HLS 或分段 mp4）。前端代码放在 web/ 目录，Crow 将其作为静态资源挂载。

---

6.9 NPU 管理调度

类 NPUManager（单例模式）
由于 RK3576 NPU 同时只能运行一个模型，需要一个全局调度器负责模型加载/卸载，并保证互斥访问。

```cpp
class NPUManager {
public:
    static NPUManager& Instance();
    bool LoadDetectorModel(const std::string& path);
    bool LoadCLIPImageModel(const std::string& path);
    bool LoadCLIPTextModel(const std::string& path);
    bool LoadVLMModel(const std::string& path);
    void UnloadAll();
    // 获取当前加载的模型类型
    std::string CurrentModel();
    // 锁定/解锁 NPU（用于线程同步）
    void Lock();
    void Unlock();
private:
    std::mutex npu_mutex_;
    rknn_context current_ctx_;
    std::string current_model_name_;
};
```

典型使用场景：

· 检测线程持续占用 NPU，周期性地（如每 30 帧）释放 NPU 给 CLIP 图像编码器编码一批特征，然后重新加载检测模型。
· VLM 调用时，先保存当前 NPU 上下文（或直接卸载），加载 VLM 模型，推理完毕后再恢复检测模型。

优化策略：
若 SDK 支持多上下文（multi-ctx），可同时加载多个模型并切换使用，无需销毁重建。但仍需互斥锁保证推理串行。

---

7. 多线程架构

系统采用固定数量线程，避免频繁创建销毁。

线程名称 数量 功能 主要数据交互
CameraThread 每路1个 GStreamer 主循环，向 FrameQueue 推帧 共享 FrameQueue
DetectThread 1个 从 FrameQueue 取帧，目标检测，特征编码，事件入库 EventDB, Retriever
VLMManageThread 1个 监听 VLM 请求队列，按需加载模型并推理 请求队列
WebThread 1个 处理 HTTP 请求 检索器、事件DB、录像文件
CleanupThread 1个 定时清理过期录像和向量索引 文件系统、Retriever

同步机制：

· FrameQueue 使用 std::condition_variable + std::mutex 保护的有界队列，避免解码线程生产过快撑爆内存。
· 检索器添加向量时加锁（写少读多），查询时加共享锁（若使用 C++17 shared_mutex）。
· NPU 操作通过 NPUManager::Lock() 全局互斥。

线程安全保证： 所有共享资源（数据库、检索器、队列）均使用 mutex 保护。

---

8. 配置文件说明

config/config.json 结构：

```json
{
  "cameras": [
    {"id": 0, "rtsp": "rtsp://192.168.1.101/stream1", "enabled": true},
    {"id": 1, "rtsp": "rtsp://192.168.1.102/stream1", "enabled": true},
    ...
  ],
  "storage": {
    "video_path": "/mnt/ssd/video",
    "snapshot_path": "/mnt/ssd/snapshots",
    "retention_days": 7
  },
  "models": {
    "detector": "models/yolov8n.rknn",
    "clip_img": "models/mobileclip_s2_img.rknn",
    "clip_txt": "models/mobileclip_s2_txt.rknn",
    "vlm": "models/minicpm-v2.rknn"
  },
  "detection": {
    "fps": 3,
    "confidence_threshold": 0.25,
    "nms_threshold": 0.45
  },
  "web": {
    "port": 8080,
    "static_dir": "web/"
  },
  "log_level": "info"
}
```

---

9. 构建与部署

9.1 交叉编译环境搭建（在 x86 PC 上）

1. 安装 Rockchip 提供的 gcc-linaro-7.5.0-arm-linux-gnueabihf 或 aarch64-none-linux-gnu 工具链。
2. 下载 RKNN API 的 C 头文件与 librknn_api.so，放入 3rdparty/rknn_api/。
3. 交叉编译 OpenCV、Faiss、SQLite3，指定 sysroot 为 RK3576 系统根文件。
4. 设置 CMAKE_TOOLCHAIN_FILE。

示例 toolchain 文件：

```cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-none-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-none-linux-gnu-g++)
set(CMAKE_SYSROOT /path/to/rk3576/sysroot)
```

9.2 CMake 构建命令

```bash
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain.cmake -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

9.3 部署到设备

将 nvrbox 可执行文件、config.json、models/ 目录、web/ 目录和依赖库（libfaiss.so, libsqlite3.so, OpenCV 动态库等）拷贝到设备相应路径。

9.4 开机自启

创建 systemd 服务文件 /etc/systemd/system/nvrbox.service：

```ini
[Unit]
Description=NVR AI Box
After=network.target

[Service]
ExecStart=/usr/local/bin/nvrbox /etc/nvrbox/config.json
Restart=always
User=root

[Install]
WantedBy=multi-user.target
```

---

10. 运行与测试

10.1 启动程序

```bash
./nvrbox config/config.json
```

终端应显示：

· 各摄像头管线状态
· 检测 FPS
· NPU 加载信息
· Web 服务监听端口

10.2 功能验证

1. 视频预览：浏览器访问 http://<ip>:8080，应能看到 8 路视频缩略图（可选）。
2. 文本检索：POST /search 使用 curl 或 Web 界面，输入描述性文本，检查返回结果的时间戳和相关性。
3. 事件查询：GET /events?camera=0&limit=20，返回最新检测事件。
4. VLM 测试：POST /ask 携带一张图片 base64 和问题，检查返回文本。
5. 录像回放：点击搜索结果中的视频链接，确认能播放正确时间段的录像。

10.3 压力测试

· 同时接入 8 路 RTSP 流，运行 24 小时，检查内存泄漏和磁盘空间循环覆盖。
· 使用 htop 观察 CPU 负载，NPU 利用率应 < 80%，温度 < 85°C。
· 检索 10 万向量时查询延迟 < 100ms。

---

11. 性能优化建议

1. 零拷贝传输：通过 DMA-BUF 在 GStreamer、NPU、OpenCV 之间共享图像内存，减少 cv::Mat::clone() 开销。
2. 模型量化：所有模型统一使用 INT8，使用校准数据集（监控图像）提高精度。
3. NPU 批处理：如果 CLIP 图像编码支持，可以一次编码 4 张 ROI，提高 NPU 效率。
4. 检索预过滤：先用时间、摄像头等元数据过滤后再送入向量检索，缩小搜索范围。
5. 多检测线程：若 1 个检测线程处理不过来，可开 2 个，每个处理 4 路，但需注意 NPU 排队。
6. 文件存储优化：录像使用 MP4 格式，关键帧间隔设为 1 秒，便于快速 seek。

---

12. 常见问题与调试

Q1: GStreamer 提示找不到 mppvideodec？
A: 确保已安装 Rockchip MPP 包，且 GST_PLUGIN_PATH 包含 libgstrockchip.so。可通过 gst-inspect-1.0 mppvideodec 验证。

Q2: NPU 初始化失败，返回 -1？
A: 检查 galcore 驱动是否加载（lsmod | grep galcore），确认固件与内核版本匹配。也可能由于 CMA 内存不足，可通过 dmesg | grep rknn 查看详情。

Q3: VLM 推理结果乱码或答非所问？
A: 量化精度损失可能过大，尝试使用混合量化（部分层 INT8 部分 FP16）或增加校准数据。确认 text prompt 格式与训练时一致。

Q4: 多路 8 路时出现帧丢失？
A: 检查 FrameQueue 是否因消费过慢被填满，丢弃旧帧；可增大队列容量或提升检测线程优先级。

Q5: Faiss 查询慢？
A: 使用 IndexIVFFlat 并训练聚类中心，或切换为 IndexHNSW，但需注意内存占用。对于 20 万级向量，IndexFlatIP 应足够。

Q6: 程序退出后 NPU 内存未释放？
A: 务必在析构函数或信号处理中调用 rknn_destroy()，否则需要重启板子。

---

13. 附录

13.1 模型转换指南（简要）

1. 导出 ONNX 模型（如 YOLOv8n.onnx）。
2. 准备校准数据集（100~200 张监控图像）。
3. 使用 RKNN-Toolkit2 转换：
   ```python
   from rknn.api import RKNN
   rknn = RKNN()
   rknn.load_onnx('yolov8n.onnx')
   rknn.build(do_quantization=True, dataset='./dataset.txt')
   rknn.export_rknn('yolov8n.rknn')
   ```
   详细参数参考 RKNN Toolkit2 文档。

13.2 主要类接口速查

（参见各模块头文件 include/*.h）

13.3 相关资源

· RK3576 TRM 与数据手册
· RKNN API 开发指南
· GStreamer 应用开发手册
· Faiss 官方文档
· MiniCPM-V 论文与项目地址

---

文档结束

---

该文档为开发团队提供了从架构到编码的完整参考，可根据项目进展持续更新。