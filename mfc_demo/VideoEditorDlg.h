#pragma once
#include "framework.h"
#include "VideoClip.h"
#include "VideoProcessor.h"
#include <vector>
#include <string>

#define IDC_BUTTON_IMPORT      1000
#define IDC_BUTTON_TRIM        1001
#define IDC_BUTTON_REMOVE      1002
#define IDC_BUTTON_MOVEUP      1003
#define IDC_BUTTON_MOVEDOWN    1004
#define IDC_BUTTON_EXPORT      1005
#define IDC_LIST_TIMELINE      1006
#define IDC_STATIC_INFO        1007
#define IDC_EDIT_START         1008
#define IDC_EDIT_END           1009
#define IDC_STATIC_START       1010
#define IDC_STATIC_END         1011
#define IDC_BUTTON_APPLY_TRIM  1012
#define IDC_STATIC_PROGRESS    1013
#define IDC_PROGRESS_BAR       1014

class VideoEditorDlg {
private:
    HWND m_hWnd;
    HWND m_hListTimeline;
    HWND m_hEditStart;
    HWND m_hEditEnd;
    HWND m_hStaticInfo;
    HWND m_hStaticProgress;
    HWND m_hProgressBar;
    
    Timeline m_timeline;
    VideoProcessor m_processor;
    std::vector<VideoInfo> m_videoInfos;
    int m_selectedIndex;
    
    static INT_PTR CALLBACK DlgProcStatic(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
    INT_PTR DlgProc(UINT message, WPARAM wParam, LPARAM lParam);
    
    void OnInitDialog(HWND hDlg);
    void OnImportVideo();
    void OnRemoveSelected();
    void OnMoveUp();
    void OnMoveDown();
    void OnExportVideo();
    void OnTrimSelected();
    void OnApplyTrim();
    void OnSelectionChange();
    void UpdateTimelineList();
    void UpdateUIState();
    void ShowError(const std::wstring& message);
    void ShowMessage(const std::wstring& message);
    
    static void ProgressCallback(int progress, const std::wstring& message, void* userData);
    void OnProgress(int progress, const std::wstring& message);
    
    std::wstring FormatTime(double seconds);
    double ParseTime(const std::wstring& str);
    
public:
    VideoEditorDlg();
    ~VideoEditorDlg();
    
    INT_PTR DoModal(HINSTANCE hInstance, HWND hParent);
    HWND GetHwnd() const { return m_hWnd; }
};
