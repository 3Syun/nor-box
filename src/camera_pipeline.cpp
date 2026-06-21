#include"../include/camera_pipeline.h"


V4L2Capture::V4L2Capture(const char* device, int width, int height)
                        :fd_(-1),buffers_(nullptr),num_buffers_(BUFFER_COUNT),width_(width),height_(height),started_(false)
{
    buffers_ = new buffer[num_buffers_];    // 分配数组
    fd_ = open(device,O_RDWR);
    if(fd_<0){
        perror("摄像头打开失败：");
        exit(EXIT_FAILURE);
    }
    // 设置格式
    struct v4l2_format fmt = {};
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = width;
    fmt.fmt.pix.height = height;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_NV12;
    fmt.fmt.pix.field = V4L2_FIELD_ANY;
    if(ioctl(fd_,VIDIOC_S_FMT,&fmt)<0){
        perror("格式设置错误：");
        exit(EXIT_FAILURE);
    }
    printf("========格式设置成功======\n");
    printf("分辨率: %ux%u\n", fmt.fmt.pix.width, fmt.fmt.pix.height);
    printf("扫描方式(field): %u\n", fmt.fmt.pix.field);
    printf("每行字节数(bytesperline): %u\n", fmt.fmt.pix.bytesperline);
    printf("整帧字节数(sizeimage): %u\n", fmt.fmt.pix.sizeimage);
    
    //请求缓冲区
    struct v4l2_requestbuffers req = {};
    req.type = fmt.type;
    req.count = num_buffers_;
    req.memory = V4L2_MEMORY_MMAP;
    if(ioctl(fd_,VIDIOC_REQBUFS,&req)<0){
        perror("缓冲区申请失败：");
        exit(EXIT_FAILURE);
    }
    //缓冲区映射
    for(int i = 0;i<num_buffers_;i++){
        struct v4l2_buffer buf;
        buf.index = i;
        buf.type = fmt.type;
        buf.memory = req.memory;
        if(ioctl(fd_,VIDIOC_QUERYBUF,&buf)<0){
            perror("缓冲区信息填充失败：");
            exit(EXIT_FAILURE);
        }
        buffers_[i].length = buf.length;
        buffers_[i].start = mmap(NULL,buf.length,PROT_READ|PROT_WRITE,MAP_SHARED,fd_,buf.m.offset);
        if (buffers_[i].start == MAP_FAILED) {
            perror("mmap 失败");
            exit(EXIT_FAILURE);
        }
        
        printf("buffer[%d] length=%u\n ",i,buf.length);

        
    }

}
V4L2Capture::~V4L2Capture(){
    stop();
    for (unsigned int i = 0; i < num_buffers_; i++)
        munmap(buffers_[i].start, buffers_[i].length);
    delete[] buffers_;
    if (fd_ >= 0) close(fd_);
}
bool V4L2Capture::start(){
    //开始采集
    for(int i = 0;i<num_buffers_;i++){
        struct v4l2_buffer buf;
        buf.index = i;
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        if (ioctl(fd_, VIDIOC_QBUF, &buf) < 0) {
            perror("VIDIOC_QBUF");
            exit(EXIT_FAILURE);
        }
        printf("mapped and queued\n");
    }
    int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(fd_, VIDIOC_STREAMON, &type) < 0) {
        perror("VIDIOC_STREAMON");
        return false;
    }
    started_ = true;
    return true;
}
void V4L2Capture::stop(){
    if (started_) {
        int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ioctl(fd_, VIDIOC_STREAMOFF, &type);
        started_ = false;
    }    
}
bool V4L2Capture::getFrame(void** data, size_t* size, int num){
    printf("开始采集视频帧:\n");
    int n = 0;
    while(n<num){
        struct v4l2_buffer buf={};
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        ioctl(fd_,VIDIOC_DQBUF,&buf);
        //数据在这之前硬件会从入队队列中取出缓冲区自主写完，然后放入完成队列
        //打印视频信息
        printf("时间戳 %ld.%06ld 帧 %u: 大小 %u 字节\n",
       (long)buf.timestamp.tv_sec,
       (long)buf.timestamp.tv_usec,
       buf.sequence,
       buf.bytesused);
       //获取视频帧
        *data = buffers_[buf.index].start;
        *size = buf.bytesused;
       //处理完重新讲空缓冲区入队
        ioctl(fd_, VIDIOC_QBUF, &buf);
        n++;
    }
    return true;

}
