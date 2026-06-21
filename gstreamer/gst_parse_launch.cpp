#include <gst/gst.h>

int main(int argc, char *argv[]) {
    // 1. 初始化
    gst_init(&argc, &argv);

    // 2. 创建管道（可以用字符串描述，或手动创建元件并链接）
    GstElement *pipeline = gst_parse_launch(
        "v4l2src device=/dev/video0 ! videoconvert ! autovideosink", NULL);
    if (!pipeline) {
        g_printerr("管道创建失败\n");
        return -1;
    }

    // 3. 启动管道（状态转换）
    gst_element_set_state(pipeline, GST_STATE_PLAYING);

    // 4. 消息循环（监听错误或结束事件）
    GstBus *bus = gst_element_get_bus(pipeline);
    GstMessage *msg = gst_bus_timed_pop_filtered(bus, GST_CLOCK_TIME_NONE,
        (GstMessageType)(GST_MESSAGE_ERROR | GST_MESSAGE_EOS));
    if (msg != NULL) {
        GError *err;
        gchar *debug;
        switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_ERROR:
            gst_message_parse_error(msg, &err, &debug);
            g_printerr("错误: %s\n", err->message);
            g_error_free(err);
            g_free(debug);
            break;
        case GST_MESSAGE_EOS:
            g_print("流结束\n");
            break;
        }
        gst_message_unref(msg);
    }

    // 5. 清理
    gst_object_unref(bus);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    return 0;
}