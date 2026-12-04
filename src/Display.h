#pragma once

// Bộ đệm theo điểm ảnh vật lý thật của màn hình; cửa sổ giữ đúng kích thước DPI để không bị Windows phóng mờ.
class Display
{
public:
    bool configure(bool lowVram = false, bool editor = false);
    bool toggle();
    bool fullscreen() const;
    int width() const { return width_; }
    int height() const { return height_; }
    int windowWidth() const { return windowWidth_; }
    int windowHeight() const { return windowHeight_; }
private:
    int width_ = 0, height_ = 0;
    int windowWidth_ = 1280, windowHeight_ = 720;
};
