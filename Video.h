#pragma once
#include "Xs/Xs.h"

extern "C" {
#include "ffmpeg/include/libavformat/avformat.h"
#include "ffmpeg/include/libavcodec/avcodec.h"
#include "ffmpeg/include/libswscale/swscale.h"
#include "ffmpeg/include/libavutil/imgutils.h"
}

namespace VideoLoader
{
    // 打开视频（只需调用一次）
    bool OpenVideo(const std::wstring& path);

    // 每帧调用
    bool GetNowFps(xs::IMAGE& outs);

    // 关闭并释放资源（结束时调用，可重复调用）
    void CloseVideo();
}