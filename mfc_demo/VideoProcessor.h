#pragma once
#include <string>
#include <vector>
#include "VideoClip.h"

struct VideoInfo {
    std::wstring filePath;
    double duration;
    int width;
    int height;
    double fps;
    std::wstring codecName;
    long long bitrate;
    
    VideoInfo() : duration(0), width(0), height(0), fps(0), bitrate(0) {}
};

enum class ProcessStatus {
    Idle,
    Running,
    Completed,
    Failed,
    Cancelled
};

typedef void (*ProgressCallback)(int progress, const std::wstring& message, void* userData);

class VideoProcessor {
private:
    std::wstring m_ffmpegPath;
    std::wstring m_ffprobePath;
    ProgressCallback m_progressCallback;
    void* m_callbackUserData;
    ProcessStatus m_status;
    bool m_cancelled;
    
    std::wstring ExecuteCommand(const std::wstring& command);
    std::wstring BuildFFmpegPath();
    std::wstring BuildFFprobePath();
    
public:
    VideoProcessor();
    ~VideoProcessor();
    
    void SetProgressCallback(ProgressCallback callback, void* userData);
    
    bool Initialize();
    bool IsFFmpegAvailable() const;
    
    bool GetVideoInfo(const std::wstring& filePath, VideoInfo& info);
    
    bool TrimVideo(const std::wstring& inputPath, 
                   const std::wstring& outputPath,
                   double startTime, 
                   double duration);
    
    bool ConcatenateVideos(const std::vector<VideoSegment>& segments,
                           const std::wstring& outputPath);
    
    bool ExportTimeline(const Timeline& timeline, 
                        const std::wstring& outputPath,
                        const std::wstring& codec = L"libx264",
                        const std::wstring& preset = L"medium");
    
    void Cancel();
    ProcessStatus GetStatus() const { return m_status; }
    bool IsCancelled() const { return m_cancelled; }
    
    std::wstring GetLastError() const { return m_lastError; }
    
private:
    std::wstring m_lastError;
    bool CreateConcatFile(const std::vector<std::wstring>& tempFiles, 
                          const std::wstring& concatFilePath);
    std::wstring GenerateTempFileName();
};
