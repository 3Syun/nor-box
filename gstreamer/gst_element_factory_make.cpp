#include <gst/gst.h>
//手动构建v4l2src ! videoconvert ! autovideosink 管道：从摄像头抓取视频 → 自动转换格式 → 自动选最佳方式显示出来
int main(int argc, char *argv[]) {
    gst_init(&argc, &argv);

    GstElement *pipeline = gst_pipeline_new("my-pipeline");//创建一个空的管道对象，可以用 gst_element_factory_make("pipeline", name) 达到相同效果
    //管道（Pipeline） 是容纳所有元素并控制其运行的顶级容器，gst_bin_add把元素加入管道
    //管道是一种特殊的元素

    // 创建三个元素
    GstElement *src = gst_element_factory_make("v4l2src", "source");//创建数据源元素
    GstElement *convert = gst_element_factory_make("videoconvert", "converter");//创建色彩转换器
    GstElement *sink = gst_element_factory_make("autovideosink", "display");//创建输出端（自动选择显示）

    if (!src || !convert || !sink) {
        g_printerr("创建元素失败。\n");
        return -1;
    }

    // 设置属性（指定摄像头设备）
    g_object_set(src, "device", "/dev/video0", NULL);

    // 将元素加入管道（管道是一个特殊的 bin）
    gst_bin_add_many(GST_BIN(pipeline), src, convert, sink, NULL);
    //第一个参数是目标容器，必须是 GstBin * 类型，管道就是一种GstBin（GstPipeline 继承自 GstBin，而 GstBin 继承自 GstElement）
    //后续参数就是要加入容器的元素，最后一定要以NULL结尾
    //总结作用就是：把创建好的元素“放入”一个 bin 中，从而纳入该 bin 的管理范围。当 bin 的状态改变时（如 PLAYING → PAUSED），它会递归地改变所有子元素的状态；当 bin 被销毁时，子元素也会被一同释放。

    //添加到 bin 后，调用者应立即释放自己的引用，将所有权完全移交给 bin，否则会造成内存泄露
    gst_object_unref(src);
    gst_object_unref(conv);
    gst_object_unref(sink);
    /*
    如果 src、convert、sink 在管道运行期间还需要用（比如动态改属性），可以先不 unref，
    但必须在最终不再使用时调用 gst_object_unref。更安全的做法是：添加后立即 unref，需要操作时用 gst_bin_get_by_name() 重新获取临时引用
    GstElement *tmp = gst_bin_get_by_name(GST_BIN(pipeline), "source");
    g_object_set(tmp, "device", "/dev/video1", NULL);
    gst_object_unref(tmp); // 用完后释放临时引用
    */

    // 链接元素（从 src 到 convert 到 sink）
    if (!gst_element_link_many(src, convert, sink, NULL)) {//将多个元素按顺序串联成一条链
        g_printerr("链接元素失败。\n");
        return -1;
        /*
        两个元素能够成功链接，必须满足pad 兼容性：
        1、上游元素的 src pad（输出端口） 的格式和能力（caps）必须与下游元素的 sink pad（输入端口） 兼容。
        2、gst_element_link 会尝试协商出最佳格式，如果无法找到共同的格式，链接失败。
        3、比如 v4l2src 的输出可能是 YUYV，而 autovideosink 的输入可能需要 RGB，中间插入 videoconvert 就是为了自动转换格式，让上下游兼容。
        */

    // 启动管道
    gst_element_set_state(pipeline, GST_STATE_PLAYING);//改变一个元素（以及它内部所有子元素）的工作状态
    /*
    GST_STATE_NULL —— 初始/终结状态
    GST_STATE_READY —— 资源已分配
    GST_STATE_PAUSED —— 已准备好，但数据流暂停
    GST_STATE_PLAYING —— 正在运行
    当调用 gst_element_set_state(pipeline, GST_STATE_PLAYING) 时，内部执行的动作是：
    如果 pipeline 当前是 NULL：先上升到 READY（打开设备等），
    再上升到 PAUSED（启动数据流、预卷），
    最后进入 PLAYING（释放预卷的数据、开始实时运行）。
    对于 live source（如摄像头），从 PAUSED 到 PLAYING 几乎是瞬时的；对于非 live 源（如文件），需要预卷直到有数据可以立即输出。
    */

    // ... 运行事件循环 ...

    // 清理
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);//必须要释放管道
    return 0;
}