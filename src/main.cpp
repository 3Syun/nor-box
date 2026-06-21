#include"../include/camera_pipeline.h"

int main(){
    void* data;
    size_t size;
    V4L2Capture test(DEVICE,WIDTH,HEIGHT);
    test.start();
    test.getFrame(&data,&size,1000);
    test.stop();


    return 0;
}