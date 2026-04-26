#include "framework.h"
#include "VideoProcessor.h"
#include <sstream>
#include <fstream>
#include <codecvt>
#include <locale>
#include <thread>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

static std::wstring StringToWString(const std::string& str) {
    if (str.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, NULL, 0);
    std::wstring wstr(size - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &wstr[0], size);
    return wstr;
}

static std::string WStringToString(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, NULL, 0, NULL, NULL);
    std::string str(size - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &str[0], size, NULL, NULL);
    return str;
}

VideoProcessor::VideoProcessor() 
    : m_progressCallback(NULL)
    , m_callbackUserData(NULL)
    , m_status(ProcessStatus::Idle)
    , m_cancelled(false)
{
    m_ffmpegPath = BuildFFmpegPath();
    m_ffprobePath = BuildFFprobePath();
}

VideoProcessor::~VideoProcessor() {
}

std::wstring VideoProcessor::BuildFFmpegPath() {
    WCHAR path[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, path, MAX_PATH);
    
    std::wstring exePath(path);
    size_t lastSep = exePath.find_last_of(L"\\/");
    if (lastSep != std::wstring::npos) {
        exePath = exePath.substr(0, lastSep + 1);
    }
    
    return exePath + L"ffmpeg.exe";
}

std::wstring VideoProcessor::BuildFFprobePath() {
    WCHAR path[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, path, MAX_PATH);
    
    std::wstring exePath(path);
    size_t lastSep = exePath.find_last_of(L"\\/");
    if (lastSep != std::wstring::npos) {
        exePath = exePath.substr(0, lastSep + 1);
    }
    
    return exePath + L"ffprobe.exe";
}

void VideoProcessor::SetProgressCallback(ProgressCallback callback, void* userData) {
    m_progressCallback = callback;
    m_callbackUserData = userData;
}

bool VideoProcessor::Initialize() {
    return IsFFmpegAvailable();
}

bool VideoProcessor::IsFFmpegAvailable() const {
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (GetFileAttributesExW(m_ffmpegPath.c_str(), GetFileExInfoStandard, &attr)) {
        return true;
    }
    
    std::wstring sysFFmpeg = L"ffmpeg.exe";
    if (GetFileAttributesExW(sysFFmpeg.c_str(), GetFileExInfoStandard, &attr)) {
        return true;
    }
    
    return false;
}

std::wstring VideoProcessor::ExecuteCommand(const std::wstring& command) {
    std::wstring result;
    
    SECURITY_ATTRIBUTES saAttr;
    saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
    saAttr.bInheritHandle = TRUE;
    saAttr.lpSecurityDescriptor = NULL;
    
    HANDLE hReadPipe, hWritePipe;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &saAttr, 0)) {
        m_lastError = L"CreatePipe failed";
        return L"";
    }
    
    SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);
    
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;
    si.wShowWindow = SW_HIDE;
    
    ZeroMemory(&pi, sizeof(pi));
    
    std::wstring cmdLine = command;
    
    if (!CreateProcessW(NULL, &cmdLine[0], NULL, NULL, TRUE, 
                        CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WCHAR errorMsg[128];
        swprintf_s(errorMsg, L"CreateProcess failed: %lu", GetLastError());
        m_lastError = errorMsg;
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        return L"";
    }
    
    CloseHandle(hWritePipe);
    
    DWORD bytesRead;
    CHAR buffer[4096];
    while (ReadFile(hReadPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
        buffer[bytesRead] = '\0';
        result += StringToWString(std::string(buffer));
    }
    
    CloseHandle(hReadPipe);
    
    WaitForSingleObject(pi.hProcess, INFINITE);
    
    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    
    if (exitCode != 0) {
        WCHAR codeStr[64];
        swprintf_s(codeStr, L"Process exited with code: %lu\n", exitCode);
        m_lastError = codeStr + result;
        return L"";
    }
    
    return result;
}

bool VideoProcessor::GetVideoInfo(const std::wstring& filePath, VideoInfo& info) {
    info = VideoInfo();
    info.filePath = filePath;
    
    std::wstring ffprobePath = m_ffprobePath;
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (!GetFileAttributesExW(ffprobePath.c_str(), GetFileExInfoStandard, &attr)) {
        ffprobePath = L"ffprobe.exe";
    }
    
    std::wstringstream cmd;
    cmd << L"\"" << ffprobePath << L"\" -v quiet -print_format json -show_format -show_streams \"" 
        << filePath << L"\"";
    
    std::wstring output = ExecuteCommand(cmd.str());
    if (output.empty()) {
        return false;
    }
    
    size_t durationPos = output.find(L"\"duration\"");
    if (durationPos != std::wstring::npos) {
        size_t colonPos = output.find(L":", durationPos);
        if (colonPos != std::wstring::npos) {
            size_t valStart = output.find_first_of(L"0123456789.", colonPos);
            if (valStart != std::wstring::npos) {
                info.duration = _wtof(output.c_str() + valStart);
            }
        }
    }
    
    size_t widthPos = output.find(L"\"width\"");
    if (widthPos != std::wstring::npos) {
        size_t colonPos = output.find(L":", widthPos);
        if (colonPos != std::wstring::npos) {
            info.width = _wtoi(output.c_str() + colonPos + 1);
        }
    }
    
    size_t heightPos = output.find(L"\"height\"");
    if (heightPos != std::wstring::npos) {
        size_t colonPos = output.find(L":", heightPos);
        if (colonPos != std::wstring::npos) {
            info.height = _wtoi(output.c_str() + colonPos + 1);
        }
    }
    
    size_t fpsPos = output.find(L"\"r_frame_rate\"");
    if (fpsPos != std::wstring::npos) {
        size_t quotePos = output.find(L"\"", fpsPos + 15);
        if (quotePos != std::wstring::npos) {
            size_t endQuote = output.find(L"\"", quotePos + 1);
            if (endQuote != std::wstring::npos) {
                std::wstring fpsStr = output.substr(quotePos + 1, endQuote - quotePos - 1);
                size_t slashPos = fpsStr.find(L"/");
                if (slashPos != std::wstring::npos) {
                    double num = _wtof(fpsStr.c_str());
                    double den = _wtof(fpsStr.c_str() + slashPos + 1);
                    if (den > 0) info.fps = num / den;
                } else {
                    info.fps = _wtof(fpsStr.c_str());
                }
            }
        }
    }
    
    size_t bitratePos = output.find(L"\"bit_rate\"");
    if (bitratePos != std::wstring::npos) {
        size_t quotePos = output.find(L"\"", bitratePos + 12);
        if (quotePos != std::wstring::npos) {
            size_t endQuote = output.find(L"\"", quotePos + 1);
            if (endQuote != std::wstring::npos) {
                std::wstring bitrateStr = output.substr(quotePos + 1, endQuote - quotePos - 1);
                info.bitrate = _wtoll(bitrateStr.c_str());
            }
        }
    }
    
    size_t codecPos = output.find(L"\"codec_name\"");
    if (codecPos != std::wstring::npos) {
        size_t quotePos = output.find(L"\"", codecPos + 13);
        if (quotePos != std::wstring::npos) {
            size_t endQuote = output.find(L"\"", quotePos + 1);
            if (endQuote != std::wstring::npos) {
                info.codecName = output.substr(quotePos + 1, endQuote - quotePos - 1);
            }
        }
    }
    
    return true;
}

bool VideoProcessor::TrimVideo(const std::wstring& inputPath, 
                               const std::wstring& outputPath,
                               double startTime, 
                               double duration) {
    m_status = ProcessStatus::Running;
    m_cancelled = false;
    
    std::wstring ffmpegPath = m_ffmpegPath;
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (!GetFileAttributesExW(ffmpegPath.c_str(), GetFileExInfoStandard, &attr)) {
        ffmpegPath = L"ffmpeg.exe";
    }
    
    std::wstringstream cmd;
    cmd << L"\"" << ffmpegPath << L"\" -y -ss " << startTime 
        << L" -i \"" << inputPath << L"\" -t " << duration
        << L" -c copy \"" << outputPath << L"\"";
    
    if (m_progressCallback) {
        m_progressCallback(10, L"Trimming video...", m_callbackUserData);
    }
    
    std::wstring result = ExecuteCommand(cmd.str());
    
    if (result.empty() && !m_lastError.empty()) {
        std::wstringstream cmdReEncode;
        cmdReEncode << L"\"" << ffmpegPath << L"\" -y -ss " << startTime 
            << L" -i \"" << inputPath << L"\" -t " << duration
            << L" \"" << outputPath << L"\"";
        
        result = ExecuteCommand(cmdReEncode.str());
    }
    
    if (m_progressCallback) {
        m_progressCallback(100, L"Trim completed", m_callbackUserData);
    }
    
    if (result.empty() && !m_lastError.empty()) {
        m_status = ProcessStatus::Failed;
        return false;
    }
    
    m_status = ProcessStatus::Completed;
    return true;
}

std::wstring VideoProcessor::GenerateTempFileName() {
    WCHAR tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    
    WCHAR tempFile[MAX_PATH];
    GetTempFileNameW(tempPath, L"vid_", 0, tempFile);
    
    std::wstring result = tempFile;
    result += L".mp4";
    return result;
}

bool VideoProcessor::CreateConcatFile(const std::vector<std::wstring>& tempFiles, 
                                       const std::wstring& concatFilePath) {
    std::wofstream file(concatFilePath);
    if (!file.is_open()) {
        m_lastError = L"Cannot create concat file";
        return false;
    }
    
    file.imbue(std::locale(std::locale(), new std::codecvt_utf8<wchar_t>));
    
    for (size_t i = 0; i < tempFiles.size(); i++) {
        file << L"file '" << tempFiles[i] << L"'\n";
    }
    
    file.close();
    return true;
}

bool VideoProcessor::ConcatenateVideos(const std::vector<VideoSegment>& segments,
                                        const std::wstring& outputPath) {
    m_status = ProcessStatus::Running;
    m_cancelled = false;
    
    if (segments.empty()) {
        m_lastError = L"No segments to concatenate";
        m_status = ProcessStatus::Failed;
        return false;
    }
    
    if (segments.size() == 1) {
        if (m_progressCallback) {
            m_progressCallback(50, L"Copying single segment...", m_callbackUserData);
        }
        
        if (segments[0].startTime == 0 && 
            (segments[0].endTime <= 0 || segments[0].duration == segments[0].endTime)) {
            if (CopyFileW(segments[0].filePath.c_str(), outputPath.c_str(), FALSE)) {
                m_status = ProcessStatus::Completed;
                return true;
            }
        }
        
        bool result = TrimVideo(segments[0].filePath, outputPath, 
                                 segments[0].startTime, segments[0].duration);
        return result;
    }
    
    std::vector<std::wstring> tempFiles;
    std::wstring concatFilePath = GenerateTempFileName();
    concatFilePath = concatFilePath.substr(0, concatFilePath.find_last_of(L".")) + L".txt";
    
    int totalSegments = static_cast<int>(segments.size());
    
    for (int i = 0; i < totalSegments; i++) {
        if (m_cancelled) {
            m_status = ProcessStatus::Cancelled;
            for (size_t j = 0; j < tempFiles.size(); j++) {
                DeleteFileW(tempFiles[j].c_str());
            }
            DeleteFileW(concatFilePath.c_str());
            return false;
        }
        
        if (m_progressCallback) {
            int progress = (i * 80) / totalSegments;
            std::wstringstream msg;
            msg << L"Processing segment " << (i + 1) << L"/" << totalSegments;
            m_progressCallback(progress, msg.str(), m_callbackUserData);
        }
        
        std::wstring tempFile = GenerateTempFileName();
        tempFiles.push_back(tempFile);
        
        const VideoSegment& seg = segments[i];
        
        if (seg.startTime == 0 && seg.duration <= 0) {
            if (!CopyFileW(seg.filePath.c_str(), tempFile.c_str(), FALSE)) {
                TrimVideo(seg.filePath, tempFile, 0, 360000);
            }
        } else {
            if (!TrimVideo(seg.filePath, tempFile, seg.startTime, seg.duration)) {
                for (size_t j = 0; j < tempFiles.size(); j++) {
                    DeleteFileW(tempFiles[j].c_str());
                }
                m_status = ProcessStatus::Failed;
                return false;
            }
        }
    }
    
    if (!CreateConcatFile(tempFiles, concatFilePath)) {
        for (size_t j = 0; j < tempFiles.size(); j++) {
            DeleteFileW(tempFiles[j].c_str());
        }
        m_status = ProcessStatus::Failed;
        return false;
    }
    
    if (m_progressCallback) {
        m_progressCallback(85, L"Merging videos...", m_callbackUserData);
    }
    
    std::wstring ffmpegPath = m_ffmpegPath;
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (!GetFileAttributesExW(ffmpegPath.c_str(), GetFileExInfoStandard, &attr)) {
        ffmpegPath = L"ffmpeg.exe";
    }
    
    std::wstringstream cmd;
    cmd << L"\"" << ffmpegPath << L"\" -y -f concat -safe 0 -i \"" 
        << concatFilePath << L"\" -c copy \"" << outputPath << L"\"";
    
    std::wstring result = ExecuteCommand(cmd.str());
    
    for (size_t j = 0; j < tempFiles.size(); j++) {
        DeleteFileW(tempFiles[j].c_str());
    }
    DeleteFileW(concatFilePath.c_str());
    
    if (m_progressCallback) {
        m_progressCallback(100, L"Merge completed", m_callbackUserData);
    }
    
    if (result.empty() && !m_lastError.empty()) {
        m_status = ProcessStatus::Failed;
        return false;
    }
    
    m_status = ProcessStatus::Completed;
    return true;
}

bool VideoProcessor::ExportTimeline(const Timeline& timeline, 
                                     const std::wstring& outputPath,
                                     const std::wstring& codec,
                                     const std::wstring& preset) {
    std::vector<VideoSegment> segments;
    for (size_t i = 0; i < timeline.GetSegmentCount(); i++) {
        segments.push_back(timeline.GetSegment(i));
    }
    
    return ConcatenateVideos(segments, outputPath);
}

void VideoProcessor::Cancel() {
    m_cancelled = true;
}
