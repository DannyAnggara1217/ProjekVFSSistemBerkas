#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

#define ID_ADDRESS 101
#define ID_LIST 102
#define ID_UP 103
#define ID_REFRESH 104
#define ID_NEW_FOLDER 105
#define ID_NEW_FILE 106
#define ID_DELETE 107
#define ID_RENAME 108
#define ID_COPY 109
#define ID_PASTE 110
#define ID_IMPORT 111
#define ID_EXPORT 112
#define ID_STATUS 113
#define ID_SEARCH_EDIT 114
#define ID_SEARCH 115
#define ID_PROPERTIES 116

HINSTANCE g_instance;
HWND g_main, g_address, g_list, g_status;
std::string g_currentPath;
std::string g_rootPath;
std::string g_copiedFile;
HWND g_searchEdit;
std::vector<std::string> g_displayPaths;

std::string JoinPath(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    if (a[a.size()-1] == '\\') return a + b;
    return a + "\\" + b;
}

std::string GetSelectedPath() {
    int index = ListView_GetNextItem(g_list, -1, LVNI_SELECTED);
    if (index < 0) return "";
    if (index < (int)g_displayPaths.size()) return g_displayPaths[index];
    char name[MAX_PATH] = {};
    ListView_GetItemText(g_list, index, 0, name, MAX_PATH);
    return JoinPath(g_currentPath, name);
}

std::string FormatSize(ULONGLONG size) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double value = (double)size;
    int unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    std::ostringstream out;
    out << std::fixed << std::setprecision(unit == 0 ? 0 : 2) << value << " " << units[unit];
    return out.str();
}

std::string FormatTime(const FILETIME& ft) {
    SYSTEMTIME st;
    if (!FileTimeToSystemTime(&ft, &st)) return "";
    char buffer[64];
    sprintf(buffer, "%02d/%02d/%04d %02d:%02d",
            st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute);
    return buffer;
}

void SetStatus(const char* message) {
    if (g_status) SetWindowTextA(g_status, message);
}

void RefreshList() {
    ListView_DeleteAllItems(g_list);
    g_displayPaths.clear();
    WIN32_FIND_DATAA data;
    std::string pattern = JoinPath(g_currentPath, "*");
    HANDLE find = FindFirstFileA(pattern.c_str(), &data);
    int count = 0;

    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(data.cFileName, ".") || !strcmp(data.cFileName, "..")) continue;

            bool isDir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            LVITEMA item = {};
            item.mask = LVIF_TEXT;
            item.iItem = count;
            item.pszText = data.cFileName;
            ListView_InsertItem(g_list, &item);
            g_displayPaths.push_back(JoinPath(g_currentPath, data.cFileName));

            ListView_SetItemText(g_list, count, 1, (LPSTR)(isDir ? "Folder" : "File"));

            ULONGLONG size = ((ULONGLONG)data.nFileSizeHigh << 32) | data.nFileSizeLow;
            std::string sizeText = isDir ? "" : FormatSize(size);
            ListView_SetItemText(g_list, count, 2, (LPSTR)sizeText.c_str());

            std::string timeText = FormatTime(data.ftLastWriteTime);
            ListView_SetItemText(g_list, count, 3, (LPSTR)timeText.c_str());
            ListView_SetItemText(g_list, count, 4, (LPSTR)g_currentPath.c_str());
            ++count;
        } while (FindNextFileA(find, &data));
        FindClose(find);
    }

    SetWindowTextA(g_address, g_currentPath.c_str());
    char status[256];
    sprintf(status, "%d item(s)    |    %s", count, g_currentPath.c_str());
    SetStatus(status);
}

bool IsDirectory(const std::string& path) {
    DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool IsInsideVirtualDisk(const std::string& path) {
    char fullPath[MAX_PATH] = {};
    if (!GetFullPathNameA(path.c_str(), MAX_PATH, fullPath, NULL)) return false;

    std::string candidate = fullPath;
    std::string root = g_rootPath;

    while (root.size() > 3 && (root[root.size() - 1] == '\\' || root[root.size() - 1] == '/'))
        root.erase(root.size() - 1);

    if (_strnicmp(candidate.c_str(), root.c_str(), root.size()) != 0) return false;
    if (candidate.size() == root.size()) return true;

    return candidate[root.size()] == '\\' || candidate[root.size()] == '/';
}

void Navigate(const std::string& path) {
    if (!IsInsideVirtualDisk(path)) {
        MessageBoxA(g_main, "Akses dibatasi hanya di dalam VFS_Disk.", "Virtual File System", MB_ICONWARNING);
        return;
    }

    char fullPath[MAX_PATH] = {};
    if (!GetFullPathNameA(path.c_str(), MAX_PATH, fullPath, NULL)) {
        MessageBoxA(g_main, "Folder tidak ditemukan atau tidak dapat diakses.", "Virtual File System", MB_ICONWARNING);
        return;
    }

    DWORD attr = GetFileAttributesA(fullPath);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        MessageBoxA(g_main, "Folder tidak ditemukan atau tidak dapat diakses.", "Virtual File System", MB_ICONWARNING);
        return;
    }

    g_currentPath = fullPath;
    RefreshList();
}

void GoUp() {
    if (_stricmp(g_currentPath.c_str(), g_rootPath.c_str()) == 0) return;
    size_t pos = g_currentPath.find_last_of("\\/");
    if (pos == std::string::npos) return;
    std::string parent = g_currentPath.substr(0, pos);
    if (parent.size() == 2 && parent[1] == ':') parent += "\\";
    if (!parent.empty()) Navigate(parent);
}

void CreateFolder() {
    std::string base = "New Folder";
    std::string path = JoinPath(g_currentPath, base);
    int n = 1;
    while (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
        char name[80];
        sprintf(name, "New Folder (%d)", n++);
        path = JoinPath(g_currentPath, name);
    }
    if (CreateDirectoryA(path.c_str(), NULL)) {
        RefreshList();
        SetStatus("Folder berhasil dibuat.");
    } else {
        MessageBoxA(g_main, "Gagal membuat folder. Periksa izin akses direktori.", "Virtual File System", MB_ICONERROR);
    }
}

void CreateFile() {
    std::string base = "New File.txt";
    std::string path = JoinPath(g_currentPath, base);
    int n = 1;
    while (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
        char name[80];
        sprintf(name, "New File (%d).txt", n++);
        path = JoinPath(g_currentPath, name);
    }
    HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        MessageBoxA(g_main, "Gagal membuat file.", "Virtual File System", MB_ICONERROR);
        return;
    }
    const char* content = "File dibuat menggunakan Virtual File System.\r\n";
    DWORD written;
    WriteFile(file, content, (DWORD)strlen(content), &written, NULL);
    CloseHandle(file);
    RefreshList();
    SetStatus("File berhasil dibuat.");
}

void DeleteSelected() {
    std::string path = GetSelectedPath();
    if (path.empty()) {
        MessageBoxA(g_main, "Pilih file atau folder terlebih dahulu.", "Virtual File System", MB_ICONINFORMATION);
        return;
    }
    char message[MAX_PATH + 100];
    sprintf(message, "Hapus item berikut?\n%s", path.c_str());
    if (MessageBoxA(g_main, message, "Konfirmasi Hapus", MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    SHFILEOPSTRUCTA op = {};
    op.wFunc = FO_DELETE;
    std::string doubleNull = path;
    doubleNull.push_back('\0');
    doubleNull.push_back('\0');
    op.pFrom = doubleNull.c_str();
    op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
    int result = SHFileOperationA(&op);
    if (result == 0 && !op.fAnyOperationsAborted) {
        RefreshList();
        SetStatus("Item berhasil dihapus.");
    } else {
        MessageBoxA(g_main, "Item gagal dihapus. Mungkin sedang digunakan atau akses ditolak.", "Virtual File System", MB_ICONERROR);
    }
}

void BeginRename() {
    int index = ListView_GetNextItem(g_list, -1, LVNI_SELECTED);
    if (index < 0) {
        MessageBoxA(g_main, "Pilih item yang ingin diubah namanya.", "Virtual File System", MB_ICONINFORMATION);
        return;
    }
    ListView_EditLabel(g_list, index);
}

void CopySelected() {
    std::string path = GetSelectedPath();
    if (path.empty()) {
        MessageBoxA(g_main, "Pilih file terlebih dahulu.", "Virtual File System", MB_ICONINFORMATION);
        return;
    }
    if (IsDirectory(path)) {
        MessageBoxA(g_main, "Fitur Copy saat ini mendukung file, bukan folder.", "Virtual File System", MB_ICONINFORMATION);
        return;
    }
    g_copiedFile = path;
    SetStatus("File disalin. Buka folder tujuan lalu pilih Paste.");
}

void PasteFile() {
    if (g_copiedFile.empty()) {
        MessageBoxA(g_main, "Belum ada file yang disalin.", "Virtual File System", MB_ICONINFORMATION);
        return;
    }
    size_t pos = g_copiedFile.find_last_of("\\/");
    std::string name = pos == std::string::npos ? g_copiedFile : g_copiedFile.substr(pos + 1);
    std::string destination = JoinPath(g_currentPath, name);
    if (GetFileAttributesA(destination.c_str()) != INVALID_FILE_ATTRIBUTES) {
        MessageBoxA(g_main, "File dengan nama yang sama sudah ada di folder tujuan.", "Virtual File System", MB_ICONWARNING);
        return;
    }
    if (CopyFileA(g_copiedFile.c_str(), destination.c_str(), TRUE)) {
        RefreshList();
        SetStatus("File berhasil disalin ke folder ini.");
    } else {
        MessageBoxA(g_main, "Gagal menyalin file.", "Virtual File System", MB_ICONERROR);
    }
}

void ImportFile() {
    char fileName[MAX_PATH] = {};
    OPENFILENAMEA ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = "All files (*.*)\0*.*\0Text files (*.txt)\0*.txt\0";
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = "Import file ke folder saat ini";
    if (!GetOpenFileNameA(&ofn)) return;

    size_t pos = std::string(fileName).find_last_of("\\/");
    std::string name = pos == std::string::npos ? fileName : std::string(fileName).substr(pos + 1);
    std::string destination = JoinPath(g_currentPath, name);
    if (GetFileAttributesA(destination.c_str()) != INVALID_FILE_ATTRIBUTES) {
        MessageBoxA(g_main, "File dengan nama yang sama sudah ada.", "Virtual File System", MB_ICONWARNING);
        return;
    }
    if (CopyFileA(fileName, destination.c_str(), TRUE)) {
        RefreshList();
        SetStatus("File berhasil diimpor.");
    } else {
        MessageBoxA(g_main, "Import gagal. Periksa izin akses.", "Virtual File System", MB_ICONERROR);
    }
}

void ExportFile() {
    std::string source = GetSelectedPath();
    if (source.empty() || IsDirectory(source)) {
        MessageBoxA(g_main, "Pilih sebuah file untuk diekspor.", "Virtual File System", MB_ICONINFORMATION);
        return;
    }
    size_t pos = source.find_last_of("\\/");
    std::string name = pos == std::string::npos ? source : source.substr(pos + 1);
    char destination[MAX_PATH];
    strncpy(destination, name.c_str(), MAX_PATH - 1);

    OPENFILENAMEA ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = "All files (*.*)\0*.*\0";
    ofn.lpstrFile = destination;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = "Export file";
    if (!GetSaveFileNameA(&ofn)) return;

    if (CopyFileA(source.c_str(), destination, FALSE)) {
        SetStatus("File berhasil diekspor.");
    } else {
        MessageBoxA(g_main, "Export gagal. Periksa izin akses atau nama file.", "Virtual File System", MB_ICONERROR);
    }
}

void OpenSelected() {
    std::string path = GetSelectedPath();
    if (path.empty()) return;
    if (IsDirectory(path)) {
        Navigate(path);
    } else {
        ShellExecuteA(g_main, "open", path.c_str(), NULL, NULL, SW_SHOWNORMAL);
    }
}


void AddSearchResult(const std::string& fullPath, const WIN32_FIND_DATAA& data, int& count) {
    bool isDir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    LVITEMA item = {};
    item.mask = LVIF_TEXT;
    item.iItem = count;
    item.pszText = (LPSTR)data.cFileName;
    ListView_InsertItem(g_list, &item);
    g_displayPaths.push_back(fullPath);

    ListView_SetItemText(g_list, count, 1, (LPSTR)(isDir ? "Folder" : "File"));
    ULONGLONG size = ((ULONGLONG)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    std::string sizeText = isDir ? "" : FormatSize(size);
    ListView_SetItemText(g_list, count, 2, (LPSTR)sizeText.c_str());
    std::string timeText = FormatTime(data.ftLastWriteTime);
    ListView_SetItemText(g_list, count, 3, (LPSTR)timeText.c_str());

    size_t pos = fullPath.find_last_of("\\\\/");
    std::string parent = pos == std::string::npos ? "" : fullPath.substr(0, pos);
    ListView_SetItemText(g_list, count, 4, (LPSTR)parent.c_str());
    ++count;
}

void SearchRecursive(const std::string& folder, const std::string& term, int& count, int depth) {
    if (depth > 64 || count >= 5000) return;
    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA(JoinPath(folder, "*").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) return;

    do {
        if (!strcmp(data.cFileName, ".") || !strcmp(data.cFileName, "..")) continue;
        std::string fullPath = JoinPath(folder, data.cFileName);

        if (_stricmp(data.cFileName, term.c_str()) == 0 ||
            _strnicmp(data.cFileName, term.c_str(), term.size()) == 0) {
            AddSearchResult(fullPath, data, count);
        }

        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
            SearchRecursive(fullPath, term, count, depth + 1);
        }
    } while (FindNextFileA(find, &data) && count < 5000);

    FindClose(find);
}

void SearchFiles() {
    char term[MAX_PATH] = {};
    GetWindowTextA(g_searchEdit, term, MAX_PATH);
    if (!term[0]) {
        MessageBoxA(g_main, "Masukkan nama atau awalan nama file yang dicari.", "Search", MB_ICONINFORMATION);
        return;
    }

    ListView_DeleteAllItems(g_list);
    g_displayPaths.clear();
    int count = 0;
    SearchRecursive(g_currentPath, term, count, 0);

    char status[256];
    sprintf(status, "%d hasil pencarian untuk: %s", count, term);
    SetStatus(status);

    if (count == 0)
        MessageBoxA(g_main, "File atau folder tidak ditemukan pada direktori ini dan subdirektorinya.", "Search", MB_ICONINFORMATION);
}

void ShowProperties() {
    std::string path = GetSelectedPath();
    if (path.empty()) {
        MessageBoxA(g_main, "Pilih file atau folder terlebih dahulu.", "Properties", MB_ICONINFORMATION);
        return;
    }

    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data)) {
        MessageBoxA(g_main, "Gagal membaca properties item.", "Virtual File System", MB_ICONWARNING);
        return;
    }

    ULONGLONG size = ((ULONGLONG)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    bool isDir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

    size_t pos = path.find_last_of("\\\\/");
    std::string name = pos == std::string::npos ? path : path.substr(pos + 1);

    char info[2048];
    sprintf(info,
        "Name: %s\nLocation: %s\nType: %s\nSize: %s\nRead Only: %s\nHidden: %s",
        name.c_str(),
        path.c_str(),
        isDir ? "Folder" : "File",
        isDir ? "-" : FormatSize(size).c_str(),
        (data.dwFileAttributes & FILE_ATTRIBUTE_READONLY) ? "Yes" : "No",
        (data.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) ? "Yes" : "No");

    MessageBoxA(g_main, info, "Virtual File Properties", MB_OK | MB_ICONINFORMATION);
}

void HandleDrop(HDROP drop) {
    UINT count = DragQueryFileA(drop, 0xFFFFFFFF, NULL, 0);
    int imported = 0;

    for (UINT i = 0; i < count; ++i) {
        char source[MAX_PATH] = {};
        DragQueryFileA(drop, i, source, MAX_PATH);
        DWORD attr = GetFileAttributesA(source);
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) continue;

        size_t pos = std::string(source).find_last_of("\\\\/");
        std::string name = pos == std::string::npos ? source : std::string(source).substr(pos + 1);
        std::string destination = JoinPath(g_currentPath, name);

        if (GetFileAttributesA(destination.c_str()) == INVALID_FILE_ATTRIBUTES &&
            CopyFileA(source, destination.c_str(), TRUE)) ++imported;
    }

    DragFinish(drop);
    RefreshList();

    char status[160];
    sprintf(status, "%d file berhasil diimpor melalui Drag and Drop.", imported);
    SetStatus(status);
}

void AddButton(HWND parent, const char* text, int id, int x, int width) {
    CreateWindowExA(0, "BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                    x, 48, width, 30, parent, (HMENU)(INT_PTR)id, g_instance, NULL);
}

void Layout(HWND hwnd) {
    RECT r;
    GetClientRect(hwnd, &r);
    int width = r.right - r.left;
    int height = r.bottom - r.top;
    MoveWindow(g_address, 12, 12, width - 24, 27, TRUE);
    MoveWindow(g_list, 12, 88, width - 24, height - 128, TRUE);
    MoveWindow(g_status, 12, height - 30, width - 24, 20, TRUE);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_address = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                    12, 12, 600, 27, hwnd, (HMENU)ID_ADDRESS, g_instance, NULL);

        AddButton(hwnd, "Up", ID_UP, 12, 55);
        AddButton(hwnd, "Refresh", ID_REFRESH, 72, 75);
        AddButton(hwnd, "New Folder", ID_NEW_FOLDER, 152, 90);
        AddButton(hwnd, "New File", ID_NEW_FILE, 247, 80);
        AddButton(hwnd, "Delete", ID_DELETE, 332, 70);
        AddButton(hwnd, "Rename (F2)", ID_RENAME, 407, 95);
        AddButton(hwnd, "Copy", ID_COPY, 507, 65);
        AddButton(hwnd, "Paste", ID_PASTE, 577, 65);
        AddButton(hwnd, "Import", ID_IMPORT, 647, 70);
        AddButton(hwnd, "Export", ID_EXPORT, 722, 70);
        AddButton(hwnd, "Properties", ID_PROPERTIES, 797, 90);
        g_searchEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                    892, 49, 155, 28, hwnd, (HMENU)ID_SEARCH_EDIT, g_instance, NULL);
        AddButton(hwnd, "Search", ID_SEARCH, 1052, 75);

        g_list = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "",
                    WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_EDITLABELS,
                    12, 88, 800, 400, hwnd, (HMENU)ID_LIST, g_instance, NULL);

        ListView_SetExtendedListViewStyle(g_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        LVCOLUMNA col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.pszText = (LPSTR)"Name"; col.cx = 360; col.iSubItem = 0; ListView_InsertColumn(g_list, 0, &col);
        col.pszText = (LPSTR)"Type"; col.cx = 100; col.iSubItem = 1; ListView_InsertColumn(g_list, 1, &col);
        col.pszText = (LPSTR)"Size"; col.cx = 120; col.iSubItem = 2; ListView_InsertColumn(g_list, 2, &col);
        col.pszText = (LPSTR)"Date Modified"; col.cx = 180; col.iSubItem = 3; ListView_InsertColumn(g_list, 3, &col);
        col.pszText = (LPSTR)"Location"; col.cx = 300; col.iSubItem = 4; ListView_InsertColumn(g_list, 4, &col);

        g_status = CreateWindowExA(0, "STATIC", "Ready", WS_CHILD | WS_VISIBLE,
                                   12, 560, 800, 20, hwnd, (HMENU)ID_STATUS, g_instance, NULL);
        SetTimer(hwnd, 1, 300, NULL);
        break;
    }
    case WM_SIZE:
        Layout(hwnd);
        break;
    case WM_TIMER:
        KillTimer(hwnd, 1);
        RefreshList();
        break;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_UP: GoUp(); break;
        case ID_REFRESH: RefreshList(); break;
        case ID_NEW_FOLDER: CreateFolder(); break;
        case ID_NEW_FILE: CreateFile(); break;
        case ID_DELETE: DeleteSelected(); break;
        case ID_RENAME: BeginRename(); break;
        case ID_COPY: CopySelected(); break;
        case ID_PASTE: PasteFile(); break;
        case ID_IMPORT: ImportFile(); break;
        case ID_EXPORT: ExportFile(); break;
        case ID_SEARCH: SearchFiles(); break;
        case ID_PROPERTIES: ShowProperties(); break;
        case ID_SEARCH_EDIT:
            if (HIWORD(wParam) == EN_MAXTEXT) break;
            break;
        case ID_ADDRESS:
            if (HIWORD(wParam) == EN_KILLFOCUS) {
                char path[MAX_PATH] = {};
                GetWindowTextA(g_address, path, MAX_PATH);
                Navigate(path);
            }
            break;
        }
        break;
    case WM_DROPFILES:
        HandleDrop((HDROP)wParam);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_F2) BeginRename();
        if (wParam == VK_DELETE) DeleteSelected();
        if (wParam == VK_BACK) GoUp();
        if (wParam == VK_RETURN) {
            char path[MAX_PATH] = {};
            GetWindowTextA(g_address, path, MAX_PATH);
            Navigate(path);
        }
        break;
    case WM_NOTIFY: {
        LPNMHDR hdr = (LPNMHDR)lParam;
        if (hdr->idFrom == ID_LIST && hdr->code == NM_DBLCLK) {
            OpenSelected();
            return 0;
        }
        if (hdr->idFrom == ID_LIST && hdr->code == LVN_ENDLABELEDITA) {
            NMLVDISPINFOA* info = (NMLVDISPINFOA*)lParam;
            if (info->item.pszText && info->item.pszText[0]) {
                int index = info->item.iItem;
                std::string from = (index >= 0 && index < (int)g_displayPaths.size())
                    ? g_displayPaths[index] : GetSelectedPath();
                size_t slash = from.find_last_of("\\\\/");
                std::string parent = slash == std::string::npos ? g_currentPath : from.substr(0, slash);
                std::string to = JoinPath(parent, info->item.pszText);
                if (MoveFileA(from.c_str(), to.c_str())) {
                    RefreshList();
                    SetStatus("Nama item berhasil diubah.");
                } else {
                    MessageBoxA(hwnd, "Gagal mengubah nama item.", "Virtual File System", MB_ICONERROR);
                }
            }
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    g_instance = hInstance;
    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    char startPath[MAX_PATH];
    if (!GetCurrentDirectoryA(MAX_PATH, startPath)) strcpy(startPath, "C:\\");
    g_rootPath = JoinPath(startPath, "VFS_Disk");

    DWORD rootAttr = GetFileAttributesA(g_rootPath.c_str());
    if (rootAttr == INVALID_FILE_ATTRIBUTES) {
        if (!CreateDirectoryA(g_rootPath.c_str(), NULL)) {
            MessageBoxA(NULL, "Gagal membuat folder VFS_Disk.", "Virtual File System", MB_ICONERROR);
            return 0;
        }
    } else if (!(rootAttr & FILE_ATTRIBUTE_DIRECTORY)) {
        MessageBoxA(NULL, "Nama VFS_Disk sudah digunakan oleh sebuah file.", "Virtual File System", MB_ICONERROR);
        return 0;
    }

    g_currentPath = g_rootPath;

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "VFS_MAIN_WINDOW";
    wc.style = CS_HREDRAW | CS_VREDRAW;
    if (!RegisterClassExA(&wc)) return 0;

    g_main = CreateWindowExA(0, wc.lpszClassName, "Hybrid Virtual File System - Win32",
                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1180, 650,
                NULL, NULL, hInstance, NULL);
    if (!g_main) return 0;

    DragAcceptFiles(g_main, TRUE);
    ShowWindow(g_main, nCmdShow);
    UpdateWindow(g_main);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}
