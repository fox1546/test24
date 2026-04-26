#include "framework.h"
#include "VideoEditorDlg.h"
#include <sstream>
#include <iomanip>
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

VideoEditorDlg::VideoEditorDlg() 
    : m_hWnd(nullptr)
    , m_hListTimeline(nullptr)
    , m_hEditStart(nullptr)
    , m_hEditEnd(nullptr)
    , m_hStaticInfo(nullptr)
    , m_hStaticProgress(nullptr)
    , m_hProgressBar(nullptr)
    , m_selectedIndex(-1)
{
    m_processor.SetProgressCallback(ProgressCallback, this);
}

VideoEditorDlg::~VideoEditorDlg() {
}

INT_PTR VideoEditorDlg::DoModal(HINSTANCE hInstance, HWND hParent) {
    return DialogBoxParamW(hInstance, MAKEINTRESOURCEW(IDD_VIDEOEDITOR_DIALOG), 
                           hParent, DlgProcStatic, (LPARAM)this);
}

INT_PTR CALLBACK VideoEditorDlg::DlgProcStatic(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    VideoEditorDlg* pThis = nullptr;
    
    if (message == WM_INITDIALOG) {
        pThis = (VideoEditorDlg*)lParam;
        SetWindowLongPtrW(hDlg, GWLP_USERDATA, (LONG_PTR)pThis);
        pThis->m_hWnd = hDlg;
    } else {
        pThis = (VideoEditorDlg*)GetWindowLongPtrW(hDlg, GWLP_USERDATA);
    }
    
    if (pThis) {
        return pThis->DlgProc(message, wParam, lParam);
    }
    
    return FALSE;
}

INT_PTR VideoEditorDlg::DlgProc(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_INITDIALOG:
        OnInitDialog(m_hWnd);
        return TRUE;
        
    case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            switch (wmId) {
            case IDC_BUTTON_IMPORT:
                OnImportVideo();
                return TRUE;
            case IDC_BUTTON_REMOVE:
                OnRemoveSelected();
                return TRUE;
            case IDC_BUTTON_MOVEUP:
                OnMoveUp();
                return TRUE;
            case IDC_BUTTON_MOVEDOWN:
                OnMoveDown();
                return TRUE;
            case IDC_BUTTON_TRIM:
                OnTrimSelected();
                return TRUE;
            case IDC_BUTTON_APPLY_TRIM:
                OnApplyTrim();
                return TRUE;
            case IDC_BUTTON_EXPORT:
                OnExportVideo();
                return TRUE;
            case IDOK:
            case IDCANCEL:
                EndDialog(m_hWnd, wmId);
                return TRUE;
            }
        }
        break;
        
    case WM_NOTIFY:
        {
            LPNMHDR pnmhdr = (LPNMHDR)lParam;
            if (pnmhdr->idFrom == IDC_LIST_TIMELINE && 
                pnmhdr->code == LVN_ITEMCHANGED) {
                OnSelectionChange();
            }
        }
        break;
        
    case WM_CLOSE:
        EndDialog(m_hWnd, IDCANCEL);
        return TRUE;
    }
    
    return FALSE;
}

void VideoEditorDlg::OnInitDialog(HWND hDlg) {
    m_hListTimeline = GetDlgItem(hDlg, IDC_LIST_TIMELINE);
    m_hEditStart = GetDlgItem(hDlg, IDC_EDIT_START);
    m_hEditEnd = GetDlgItem(hDlg, IDC_EDIT_END);
    m_hStaticInfo = GetDlgItem(hDlg, IDC_STATIC_INFO);
    m_hStaticProgress = GetDlgItem(hDlg, IDC_STATIC_PROGRESS);
    m_hProgressBar = GetDlgItem(hDlg, IDC_PROGRESS_BAR);
    
    RECT rect;
    GetClientRect(m_hListTimeline, &rect);
    int width = rect.right - rect.left;
    
    ListView_SetExtendedListViewStyle(m_hListTimeline, 
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    
    LVCOLUMNW lvcol;
    ZeroMemory(&lvcol, sizeof(lvcol));
    lvcol.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    
    lvcol.pszText = L"#";
    lvcol.cx = 40;
    lvcol.iSubItem = 0;
    ListView_InsertColumn(m_hListTimeline, 0, &lvcol);
    
    lvcol.pszText = L"文件名";
    lvcol.cx = (int)(width * 0.4);
    lvcol.iSubItem = 1;
    ListView_InsertColumn(m_hListTimeline, 1, &lvcol);
    
    lvcol.pszText = L"开始时间";
    lvcol.cx = 80;
    lvcol.iSubItem = 2;
    ListView_InsertColumn(m_hListTimeline, 2, &lvcol);
    
    lvcol.pszText = L"结束时间";
    lvcol.cx = 80;
    lvcol.iSubItem = 3;
    ListView_InsertColumn(m_hListTimeline, 3, &lvcol);
    
    lvcol.pszText = L"时长";
    lvcol.cx = 80;
    lvcol.iSubItem = 4;
    ListView_InsertColumn(m_hListTimeline, 4, &lvcol);
    
    SendMessage(m_hProgressBar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    SendMessage(m_hProgressBar, PBM_SETPOS, 0, 0);
    
    UpdateUIState();
    
    if (!m_processor.IsFFmpegAvailable()) {
        ShowMessage(L"警告: 未检测到FFmpeg。请将ffmpeg.exe和ffprobe.exe放置在程序目录或系统PATH中。");
    }
}

void VideoEditorDlg::OnImportVideo() {
    OPENFILENAMEW ofn;
    WCHAR szFile[32767] = {0};
    
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_hWnd;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = L"视频文件 (*.mp4;*.mkv;*.avi;*.mov;*.wmv)\0*.mp4;*.mkv;*.avi;*.mov;*.wmv\0"
                      L"MP4文件 (*.mp4)\0*.mp4\0"
                      L"MKV文件 (*.mkv)\0*.mkv\0"
                      L"所有文件 (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = nullptr;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = nullptr;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    
    if (GetOpenFileNameW(&ofn)) {
        std::wstring directory = szFile;
        WCHAR* p = szFile + directory.length() + 1;
        
        if (*p == 0) {
            std::wstring filePath = directory;
            VideoInfo info;
            if (m_processor.GetVideoInfo(filePath, info)) {
                m_videoInfos.push_back(info);
                m_timeline.AddSegment(VideoSegment(filePath, 0, info.duration));
            }
        } else {
            while (*p != 0) {
                std::wstring filePath = directory + L"\\" + p;
                VideoInfo info;
                if (m_processor.GetVideoInfo(filePath, info)) {
                    m_videoInfos.push_back(info);
                    m_timeline.AddSegment(VideoSegment(filePath, 0, info.duration));
                }
                p += wcslen(p) + 1;
            }
        }
        
        UpdateTimelineList();
        UpdateUIState();
    }
}

void VideoEditorDlg::OnRemoveSelected() {
    if (m_selectedIndex >= 0 && m_selectedIndex < (int)m_timeline.GetSegmentCount()) {
        m_timeline.RemoveSegment(m_selectedIndex);
        if (m_selectedIndex < (int)m_videoInfos.size()) {
            m_videoInfos.erase(m_videoInfos.begin() + m_selectedIndex);
        }
        m_selectedIndex = -1;
        UpdateTimelineList();
        UpdateUIState();
    }
}

void VideoEditorDlg::OnMoveUp() {
    if (m_selectedIndex > 0) {
        m_timeline.MoveSegmentUp(m_selectedIndex);
        std::swap(m_videoInfos[m_selectedIndex], m_videoInfos[m_selectedIndex - 1]);
        m_selectedIndex--;
        UpdateTimelineList();
        ListView_SetItemState(m_hListTimeline, m_selectedIndex, 
            LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
}

void VideoEditorDlg::OnMoveDown() {
    if (m_selectedIndex >= 0 && m_selectedIndex < (int)m_timeline.GetSegmentCount() - 1) {
        m_timeline.MoveSegmentDown(m_selectedIndex);
        std::swap(m_videoInfos[m_selectedIndex], m_videoInfos[m_selectedIndex + 1]);
        m_selectedIndex++;
        UpdateTimelineList();
        ListView_SetItemState(m_hListTimeline, m_selectedIndex, 
            LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
}

void VideoEditorDlg::OnTrimSelected() {
    if (m_selectedIndex < 0 || m_selectedIndex >= (int)m_timeline.GetSegmentCount()) {
        return;
    }
    
    const VideoSegment& seg = m_timeline.GetSegment(m_selectedIndex);
    
    WCHAR szStart[64];
    swprintf_s(szStart, L"%.3f", seg.startTime);
    SetWindowTextW(m_hEditStart, szStart);
    
    WCHAR szEnd[64];
    swprintf_s(szEnd, L"%.3f", seg.endTime);
    SetWindowTextW(m_hEditEnd, szEnd);
    
    std::wstringstream info;
    if (m_selectedIndex < (int)m_videoInfos.size()) {
        const VideoInfo& vinfo = m_videoInfos[m_selectedIndex];
        info << L"分辨率: " << vinfo.width << L"x" << vinfo.height 
             << L" | 帧率: " << std::fixed << std::setprecision(2) << vinfo.fps
             << L" | 总时长: " << FormatTime(vinfo.duration);
    } else {
        info << L"片段时长: " << FormatTime(seg.duration);
    }
    SetWindowTextW(m_hStaticInfo, info.str().c_str());
}

void VideoEditorDlg::OnApplyTrim() {
    if (m_selectedIndex < 0 || m_selectedIndex >= (int)m_timeline.GetSegmentCount()) {
        ShowError(L"请先选择一个视频片段");
        return;
    }
    
    WCHAR szStart[64] = {0};
    WCHAR szEnd[64] = {0};
    GetWindowTextW(m_hEditStart, szStart, 64);
    GetWindowTextW(m_hEditEnd, szEnd, 64);
    
    double startTime = _wtof(szStart);
    double endTime = _wtof(szEnd);
    
    if (m_selectedIndex < (int)m_videoInfos.size()) {
        const VideoInfo& info = m_videoInfos[m_selectedIndex];
        if (startTime < 0) startTime = 0;
        if (endTime > info.duration) endTime = info.duration;
    }
    
    if (startTime >= endTime) {
        ShowError(L"开始时间必须小于结束时间");
        return;
    }
    
    VideoSegment& seg = m_timeline.GetSegment(m_selectedIndex);
    double oldDuration = seg.duration;
    seg.startTime = startTime;
    seg.endTime = endTime;
    seg.duration = endTime - startTime;
    
    m_timeline.m_totalDuration += (seg.duration - oldDuration);
    
    UpdateTimelineList();
    
    WCHAR szStart2[64];
    swprintf_s(szStart2, L"%.3f", seg.startTime);
    SetWindowTextW(m_hEditStart, szStart2);
    
    WCHAR szEnd2[64];
    swprintf_s(szEnd2, L"%.3f", seg.endTime);
    SetWindowTextW(m_hEditEnd, szEnd2);
    
    ShowMessage(L"裁剪参数已应用");
}

void VideoEditorDlg::OnExportVideo() {
    if (m_timeline.GetSegmentCount() == 0) {
        ShowError(L"时间轴为空，请先添加视频素材");
        return;
    }
    
    OPENFILENAMEW ofn;
    WCHAR szFile[32767] = {0};
    
    wcscpy_s(szFile, L"output.mp4");
    
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_hWnd;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = L"MP4文件 (*.mp4)\0*.mp4\0"
                      L"MKV文件 (*.mkv)\0*.mkv\0"
                      L"AVI文件 (*.avi)\0*.avi\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = nullptr;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = nullptr;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
    
    if (GetSaveFileNameW(&ofn)) {
        std::wstring outputPath = szFile;
        
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_IMPORT), FALSE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_EXPORT), FALSE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_REMOVE), FALSE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_MOVEUP), FALSE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_MOVEDOWN), FALSE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_TRIM), FALSE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_APPLY_TRIM), FALSE);
        
        SetWindowTextW(m_hStaticProgress, L"正在导出视频...");
        
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        
        bool success = m_processor.ExportTimeline(m_timeline, outputPath);
        
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_IMPORT), TRUE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_EXPORT), TRUE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_REMOVE), TRUE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_MOVEUP), TRUE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_MOVEDOWN), TRUE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_TRIM), TRUE);
        EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_APPLY_TRIM), TRUE);
        
        SendMessage(m_hProgressBar, PBM_SETPOS, 0, 0);
        
        if (success) {
            std::wstring msg = L"视频导出成功！\n保存到: " + outputPath;
            MessageBoxW(m_hWnd, msg.c_str(), L"成功", MB_OK | MB_ICONINFORMATION);
            SetWindowTextW(m_hStaticProgress, L"导出完成");
        } else {
            std::wstring errorMsg = L"导出失败:\n" + m_processor.GetLastError();
            MessageBoxW(m_hWnd, errorMsg.c_str(), L"错误", MB_OK | MB_ICONERROR);
            SetWindowTextW(m_hStaticProgress, L"导出失败");
        }
    }
}

void VideoEditorDlg::OnSelectionChange() {
    int selectedCount = ListView_GetSelectedCount(m_hListTimeline);
    if (selectedCount == 0) {
        m_selectedIndex = -1;
    } else {
        m_selectedIndex = ListView_GetNextItem(m_hListTimeline, -1, LVNI_SELECTED);
    }
    UpdateUIState();
    
    if (m_selectedIndex >= 0) {
        OnTrimSelected();
    }
}

void VideoEditorDlg::UpdateTimelineList() {
    ListView_DeleteAllItems(m_hListTimeline);
    
    for (size_t i = 0; i < m_timeline.GetSegmentCount(); i++) {
        const VideoSegment& seg = m_timeline.GetSegment(i);
        
        LVITEMW lvi;
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT;
        lvi.iItem = (int)i;
        lvi.iSubItem = 0;
        
        WCHAR szIndex[16];
        swprintf_s(szIndex, L"%zu", i + 1);
        lvi.pszText = szIndex;
        ListView_InsertItem(m_hListTimeline, &lvi);
        
        size_t lastSep = seg.filePath.find_last_of(L"\\/");
        std::wstring fileName = (lastSep != std::wstring::npos) ? 
            seg.filePath.substr(lastSep + 1) : seg.filePath;
        ListView_SetItemText(m_hListTimeline, (int)i, 1, (LPWSTR)fileName.c_str());
        
        WCHAR szStart[32];
        swprintf_s(szStart, L"%.3f", seg.startTime);
        ListView_SetItemText(m_hListTimeline, (int)i, 2, szStart);
        
        WCHAR szEnd[32];
        swprintf_s(szEnd, L"%.3f", seg.endTime);
        ListView_SetItemText(m_hListTimeline, (int)i, 3, szEnd);
        
        ListView_SetItemText(m_hListTimeline, (int)i, 4, (LPWSTR)FormatTime(seg.duration).c_str());
    }
}

void VideoEditorDlg::UpdateUIState() {
    bool hasItems = m_timeline.GetSegmentCount() > 0;
    bool hasSelection = m_selectedIndex >= 0;
    bool canMoveUp = hasSelection && m_selectedIndex > 0;
    bool canMoveDown = hasSelection && m_selectedIndex < (int)m_timeline.GetSegmentCount() - 1;
    
    EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_REMOVE), hasSelection);
    EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_MOVEUP), canMoveUp);
    EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_MOVEDOWN), canMoveDown);
    EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_TRIM), hasSelection);
    EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_APPLY_TRIM), hasSelection);
    EnableWindow(GetDlgItem(m_hWnd, IDC_BUTTON_EXPORT), hasItems);
    EnableWindow(GetDlgItem(m_hWnd, IDC_EDIT_START), hasSelection);
    EnableWindow(GetDlgItem(m_hWnd, IDC_EDIT_END), hasSelection);
    
    std::wstringstream info;
    info << L"总片段数: " << m_timeline.GetSegmentCount() 
         << L" | 总时长: " << FormatTime(m_timeline.GetTotalDuration());
    SetWindowTextW(m_hStaticInfo, info.str().c_str());
}

void VideoEditorDlg::ShowError(const std::wstring& message) {
    MessageBoxW(m_hWnd, message.c_str(), L"错误", MB_OK | MB_ICONERROR);
}

void VideoEditorDlg::ShowMessage(const std::wstring& message) {
    SetWindowTextW(m_hStaticProgress, message.c_str());
}

void VideoEditorDlg::ProgressCallback(int progress, const std::wstring& message, void* userData) {
    VideoEditorDlg* pThis = (VideoEditorDlg*)userData;
    if (pThis) {
        pThis->OnProgress(progress, message);
    }
}

void VideoEditorDlg::OnProgress(int progress, const std::wstring& message) {
    SendMessage(m_hProgressBar, PBM_SETPOS, progress, 0);
    SetWindowTextW(m_hStaticProgress, message.c_str());
    
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

std::wstring VideoEditorDlg::FormatTime(double seconds) {
    int hours = (int)(seconds / 3600);
    int minutes = (int)((seconds - hours * 3600) / 60);
    double secs = seconds - hours * 3600 - minutes * 60;
    
    WCHAR buffer[64];
    if (hours > 0) {
        swprintf_s(buffer, L"%02d:%02d:%06.3f", hours, minutes, secs);
    } else {
        swprintf_s(buffer, L"%02d:%06.3f", minutes, secs);
    }
    return buffer;
}

double VideoEditorDlg::ParseTime(const std::wstring& str) {
    return _wtof(str.c_str());
}
