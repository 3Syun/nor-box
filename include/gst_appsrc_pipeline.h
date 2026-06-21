#ifndef GST_APPSRC_PIPELINE_H
#define GST_APPSRC_PIPELINE_H

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>
#include <string>

class GstAppSrcPipeline {
public:
    /**
     * @param width  视频宽度
     * @param height 视频高度
     * @param fps    帧率
     * @param format 像素格式字符串（例如 "YUY2", "I420", "RGB"）
     */
    GstAppSrcPipeline(int width, int height,
                      const std::string& output_dir,
                      const std::string& file_prefix = "cam",//录像文件的名称前缀
                      const std::string& format = "NV12");

    ~GstAppSrcPipeline();

    /** 启动管道（设置为 PLAYING 状态） */
    bool start();

    /** 停止管道并清理资源 */
    void stop();

    /** 推送一帧数据到管道 */
    bool pushFrame(void* data, size_t size,
                   GstClockTime pts, GstClockTime duration);

    /** 发送 EOS，通知管道数据结束 */
    void sendEOS();

    /** 检查管道是否正在播放 */
    bool isPlaying() const { return playing_; }

private:
    void buildPipeline();       // 创建并链接元素
    void destroyPipeline();     // 清理资源

    GstElement* pipeline_ = nullptr;
    GstElement* appsrc_   = nullptr;

    int width_, height_;
    std::string format_;
    std::string output_dir_;
    std::string file_prefix_;

    GstElement* pipeline_ = nullptr;
    GstElement* appsrc_   = nullptr;
    bool playing_ = false;
};

#endif // GST_APPSRC_PIPELINE_H