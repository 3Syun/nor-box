#include"../include/gst_appsrc_pipeline.h"

GstAppSrcPipeline::GstAppSrcPipeline(int width,int height,const std::string& format)
                                    :width_(width),height_(height),format_(format),
                                    output_dir_(output_dir),file_prefix_(file_prefix)
{
    buildPipeline();
}
GstAppSrcPipeline::~GstAppSrcPipeline(){
    stop();
    destroyPipeline();
}
bool GstAppSrcPipeline::start(){

}
void GstAppSrcPipeline::stop(){
    if (!playing_) return;
    gst_element_set_state(pipeline_, GST_STATE_NULL);
    playing_ = false;
}
bool GstAppSrcPipeline::pushFrame(){

}
void GstAppSrcPipeline::sendEOS(){

}
bool GstAppSrcPipeline::isPlaying(){
    if (playing_) return true;
    GstStateChangeReturn ret = gst_element_set_state(pipeline_, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE) {
        return false;
    }
    playing_ = true;
    return true;
}
void GstAppSrcPipeline::buildPipeline(){
    //1、创建主管道
    pipeline_ = gst_pipeline_new("my_pipeliner");   //新建管道
    if(!pipeline_){
        throw std::runtime_error("Failed to create GStreamer pipeline");
    }
    //2、创建基本元素
    appsrc_ = gst_element_factory_make("appsrc", "source");//外部数据注入
    GstElement* tee    = gst_element_factory_make("tee", "tee");//将一条输入流复制成多路完全相同的输出，让多个分支可以同时处理同一份数据（零拷贝），需要手动申请一个输出端（pad）
    GstElement* queue1 = gst_element_factory_make("queue", "queue-preview");//数据缓冲区
    GstElement* rate   = gst_element_factory_make("videorate", "rate");// “帧率调节器”，用来实现预览
    GstElement* sink   = gst_element_factory_make("autovideosink", "preview-sink");//视频显示
    //3、创建录像分支元素
    GstElement* queue2    = gst_element_factory_make("queue", "queue-record");//每个tee分支都需要一个queue来解耦
    GstElement* conv2     = gst_element_factory_make("videoconvert", "conv-record");//自动转换视频帧的颜色格式、分辨率（可选），让上下游能够“对话”
    //NV12 -》I420
    GstElement* encoder   = gst_element_factory_make("x264enc", "encoder");//“H.264 软编码器”。 RK3567可以换成硬件编码
    GstElement* parse     = gst_element_factory_make("h264parse", "parser");//“H.264 码流解析器”分析并重新封装 H.264 的流格式，让下游的 muxer（封装器）能够正确读取。
    //NAL-》AVC，同时解析 SPS/PPS 等信息
    GstElement* splitmux  = gst_element_factory_make("splitmuxsink", "splitmux");//“自动分段录像写入器”
    // 3. 检查元素
    if (!appsrc_ || !tee || !queue1 || !rate || !sink ||
        !queue2 || !conv2 || !encoder || !parse || !splitmux)
    {
        destroyPipeline();
        throw std::runtime_error("Failed to create one or more elements. "
                                 "Check gst-inspect-1.0 for missing plugins.");
    }

    // 4. 配置 appsrc
    //定义一个视频格式说明书（GstCaps），告诉 GStreamer “我要推送的视频长什么样”。
    //GStreamer 中的每个元件（Element）之间通过 Pad 连接，
    //而 Pad 必须协商好传输的数据格式才能连通。这个协商的依据就是 GstCaps
    GstCaps* caps = gst_caps_new_simple("video/x-raw",//媒体类型：video/x-raw（原始视频
        "format",    G_TYPE_STRING, format_.c_str(),//像素格式NV12
        "width",     G_TYPE_INT,    width_,
        "height",    G_TYPE_INT,    height_,
        "framerate", GST_TYPE_FRACTION, fps_, 1,//帧率：30/1（每秒 30 帧）
        NULL);

    //配置属性，GStreamer 的元件都是 GObject，可以使用 g_object_set 一次设置多个属性，以 NULL 结束
    g_object_set(appsrc_,//把上面创建的 caps 赋值给 appsrc
        "caps",    caps,
        "format",  GST_FORMAT_TIME, //数据推送方式：每次推送 buffer 时，必须附带时间戳（PTS）和时长（Duration）。这样下游的 videorate、splitmuxsink 才能正确工作
        "is-live", TRUE,//声明实时源
        "block",   TRUE,
        NULL);
    gst_caps_unref(caps);//释放引用

}
void GstAppSrcPipeline::destroyPipeline(){
    if (pipeline_) {
        gst_object_unref(pipeline_);
        pipeline_ = nullptr;
    }
    appsrc_ = nullptr;
}