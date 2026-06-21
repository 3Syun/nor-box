#ifndef CAMERA_PIPELINE_H      // 如果未定义该宏
#define CAMERA_PIPELINE_H      // 定义宏

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>
#include <errno.h>
#include <signal.h>
#include <atomic>

#define WIDTH  640
#define HEIGHT 480
#define BUFFER_COUNT 4
#define DEVICE "/dev/video0"


class V4L2Capture {
public:
    V4L2Capture(const char* device, int width, int height);
    ~V4L2Capture();
    bool start();
    void stop();
    // 获取一帧数据，返回指向 mmap 缓冲区的指针和大小，超时 -1 表示阻塞
    bool getFrame(void** data, size_t* size, int num);
    
private:
    int fd_;
    struct buffer {
        void*  start;
        size_t length;
    };
    buffer* buffers_;
    unsigned int num_buffers_;
    int width_, height_;
    bool started_;
};

#endif // CAMERA_PIPELINE_H