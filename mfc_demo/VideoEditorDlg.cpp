#include "framework.h"
#include "Resource.h"
#include "VideoEditorDlg.h"
#include <sstream>
#include <iomanip>
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

VideoEditorDlg::VideoEditorDlg() 
    : m_hWnd(NULL)
    , m_hListTimeline(NULL)
    , m_hEditStart(NULL)
    , m_hEditEnd(NULL)
    , m_hStaticInfo(NULL)
    , m_hStaticProgress(NULL)
    , m_hProgressBar(NULL)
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
    VideoEditorDlg* pThis = NULL;
    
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
    
    WCHAR col0[] = L"#";
    lvcol.pszText = col0;
    lvcol.cx = 40;
    lvcol.iSubItem = 0;
    ListView_InsertColumn(m_hListTimeline, 0, &lvcol);
    
    WCHAR col1[] = L"Filename";
    lvcol.pszText = col1;
    lvcol.cx = (int)(width * 0.4);
    lvcol.iSubItem = 1;
    ListView_InsertColumn(m_hListTimeline, 1, &lvcol);
    
    WCHAR col2[] = L"Start";
    lvcol.pszText = col2;
    lvcol.cx = 80;
    lvcol.iSubItem = 2;
    ListView_InsertColumn(m_hListTimeline, 2, &lvcol);
    
    WCHAR col3[] = L"End";
    lvcol.pszText = col3;
    lvcol.cx = 80;
    lvcol.iSubItem = 3;
    ListView_InsertColumn(m_hListTimeline, 3, &lvcol);
    
    WCHAR col4[] = L"Duration";
    lvcol.pszText = col4;
    lvcol.cx = 80;
    lvcol.iSubItem = 4;
    ListView_InsertColumn(m_hListTimeline, 4, &lvcol);
    
    SendMessage(m_hProgressBar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    SendMessage(m_hProgressBar, PBM_SETPOS, 0, 0);
    
    UpdateUIState();
    
    if (!m_processor.IsFFmpegAvailable()) {
        ShowMessage(L"Warning: FFmpeg not found. Place ffmpeg.exe and ffprobe.exe in program folder.");
    }
}

static void BuildFilterString(WCHAR* buffer, int bufferSize) {
    WCHAR* p = buffer;
    int remaining = bufferSize;
    
    const WCHAR* filter1 = L"Video Files (*.mp4;*.mkv;*.avi;*.mov;*.wmv)";
    const WCHAR* ext1 = L"*.mp4;*.mkv;*.avi;*.mov;*.wmv";
    const WCHAR* filter2 = L"MP4 Files (*.mp4)";
    const WCHAR* ext2 = L"*.mp4";
    const WCHAR* filter3 = L"MKV Files (*.mkv)";
    const WCHAR* ext3 = L"*.mkv";
    const WCHAR* filter4 = L"All Files (*.*)";
    const WCHAR* ext4 = L"*.*";
    
    int len;
    len = (int)wcslen(filter1) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, filter1);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(ext1) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, ext1);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(filter2) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, filter2);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(ext2) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, ext2);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(filter3) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, filter3);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(ext3) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, ext3);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(filter4) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, filter4);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(ext4) + 1;
    if (remaining > len + 1) {
        wcscpy_s(p, remaining, ext4);
        p += len;
        *p = L'\0';
    }
}

static void BuildSaveFilterString(WCHAR* buffer, int bufferSize) {
    WCHAR* p = buffer;
    int remaining = bufferSize;
    
    const WCHAR* filter1 = L"MP4 Files (*.mp4)";
    const WCHAR* ext1 = L"*.mp4";
    const WCHAR* filter2 = L"MKV Files (*.mkv)";
    const WCHAR* ext2 = L"*.mkv";
    const WCHAR* filter3 = L"AVI Files (*.avi)";
    const WCHAR* ext3 = L"*.avi";
    
    int len;
    len = (int)wcslen(filter1) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, filter1);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(ext1) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, ext1);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(filter2) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, filter2);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(ext2) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, ext2);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(filter3) + 1;
    if (remaining > len) {
        wcscpy_s(p, remaining, filter3);
        p += len;
        remaining -= len;
    }
    len = (int)wcslen(ext3) + 1;
    if (remaining > len + 1) {
        wcscpy_s(p, remaining, ext3);
        p += len;
        *p = L'\0';
    }
}

void VideoEditorDlg::OnImportVideo() {
    OPENFILENAMEW ofn;
    WCHAR szFile[32767] = {0};
    WCHAR filter[4096] = {0};
    
    BuildFilterString(filter, 4096);
    
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_hWnd;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile) / sizeof(WCHAR);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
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
        info << L"Resolution: " << vinfo.width << L"x" << vinfo.height 
             << L" | FPS: " << std::fixed << std::setprecision(2) << vinfo.fps
             << L" | Total: " << FormatTime(vinfo.duration);
    } else {
        info << L"Duration: " << FormatTime(seg.duration);
    }
    SetWindowTextW(m_hStaticInfo, info.str().c_str());
}

void VideoEditorDlg::OnApplyTrim() {
    if (m_selectedIndex < 0 || m_selectedIndex >= (int)m_timeline.GetSegmentCount()) {
        ShowError(L"Please select a video clip first");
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
        ShowError(L"Start time must be less than end time");
        return;
    }
    
    VideoSegment& seg = m_timeline.GetSegment(m_selectedIndex);
    double oldDuration = seg.duration;
    double newDuration = endTime - startTime;
    seg.startTime = startTime;
    seg.endTime = endTime;
    seg.duration = newDuration;
    
    m_timeline.UpdateSegmentDuration(m_selectedIndex, newDuration);
    
    UpdateTimelineList();
    
    WCHAR szStart2[64];
    swprintf_s(szStart2, L"%.3f", seg.startTime);
    SetWindowTextW(m_hEditStart, szStart2);
    
    WCHAR szEnd2[64];
    swprintf_s(szEnd2, L"%.3f", seg.endTime);
    SetWindowTextW(m_hEditEnd, szEnd2);
    
    ShowMessage(L"Trim settings applied");
}

void VideoEditorDlg::OnExportVideo() {
    if (m_timeline.GetSegmentCount() == 0) {
        ShowError(L"Timeline is empty. Please add video clips first.");
        return;
    }
    
    OPENFILENAMEW ofn;
    WCHAR szFile[32767] = {0};
    WCHAR filter[4096] = {0};
    
    BuildSaveFilterString(filter, 4096);
    
    wcscpy_s(szFile, L"output.mp4");
    
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_hWnd;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile) / sizeof(WCHAR);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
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
        
        SetWindowTextW(m_hStaticProgress, L"Exporting video...");
        
        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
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
            std::wstring msgText = L"Video exported successfully!\nSaved to: " + outputPath;
            MessageBoxW(m_hWnd, msgText.c_str(), L"Success", MB_OK | MB_ICONINFORMATION);
            SetWindowTextW(m_hStaticProgress, L"Export completed");
        } else {
            std::wstring errorMsg = L"Export failed:\n" + m_processor.GetLastError();
            MessageBoxW(m_hWnd, errorMsg.c_str(), L"Error", MB_OK | MB_ICONERROR);
            SetWindowTextW(m_hStaticProgress, L"Export failed");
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
    info << L"Clips: " << m_timeline.GetSegmentCount() 
         << L" | Total: " << FormatTime(m_timeline.GetTotalDuration());
    SetWindowTextW(m_hStaticInfo, info.str().c_str());
}

void VideoEditorDlg::ShowError(const std::wstring& message) {
    MessageBoxW(m_hWnd, message.c_str(), L"Error", MB_OK | MB_ICONERROR);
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
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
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
