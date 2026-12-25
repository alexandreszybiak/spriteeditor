#include "file_dialog.h"
#include <SDL_syswm.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

static HWND windowHandle(SDL_Window* owner) {
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    return SDL_GetWindowWMInfo(owner, &info) ? info.info.win.window : nullptr;
}

static std::string askPath(SDL_Window* owner, const std::string& current, bool save, bool& failed) {
    failed = false;
    fs::path start = fs::u8path(current);
    start.make_preferred();
    std::error_code ec;
    const std::wstring dir = fs::is_directory(start.parent_path(), ec)
                           ? start.parent_path().wstring() : std::wstring();
    const std::wstring name = save ? start.filename().wstring() : std::wstring();
    std::vector<wchar_t> file(32768, L'\0');  // the longest path Windows allows
    if (name.size() < file.size()) name.copy(file.data(), name.size());

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = windowHandle(owner);
    ofn.lpstrFilter = L"SpriteEditor project (*.sprs)\0*.sprs\0All files\0*.*\0";
    ofn.lpstrFile = file.data();
    ofn.nMaxFile = (DWORD)file.size();
    ofn.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
    ofn.lpstrDefExt = L"sprs";
    ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR |
                (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn)) return fs::path(file.data()).u8string();
    if (DWORD err = CommDlgExtendedError()) {  // 0: canceled
        std::fprintf(stderr, "%s dialog failed: error 0x%lx\n", save ? "Save As" : "Open",
                     (unsigned long)err);
        failed = true;
    }
    return {};
}

std::string askSavePath(SDL_Window* owner, const std::string& current, bool& failed) {
    return askPath(owner, current, true, failed);
}

std::string askOpenPath(SDL_Window* owner, const std::string& current, bool& failed) {
    return askPath(owner, current, false, failed);
}

std::string askExportFolder(SDL_Window* owner, const std::string& current, bool& failed) {
    std::string chosen;
    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IFileOpenDialog* dialog = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IFileOpenDialog, reinterpret_cast<void**>(&dialog));
    if (SUCCEEDED(hr)) {
        dialog->SetTitle(L"Export Tilesets to Folder");
        dialog->SetOkButtonLabel(L"Export");
        FILEOPENDIALOGOPTIONS options = 0;
        dialog->GetOptions(&options);
        hr = dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
        fs::path start = fs::u8path(current);
        start.make_preferred();
        IShellItem* item = nullptr;
        if (!current.empty() && SUCCEEDED(SHCreateItemFromParsingName(
                start.c_str(), nullptr, IID_IShellItem, reinterpret_cast<void**>(&item)))) {
            dialog->SetFolder(item);
            item->Release();
        }
        if (SUCCEEDED(hr)) hr = dialog->Show(windowHandle(owner));
        if (SUCCEEDED(hr)) hr = dialog->GetResult(&item);
        if (SUCCEEDED(hr)) {
            wchar_t* path = nullptr;
            hr = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
            if (SUCCEEDED(hr)) {
                chosen = fs::path(path).u8string();
                CoTaskMemFree(path);
            }
            item->Release();
        }
        dialog->Release();
    }
    if (SUCCEEDED(init)) CoUninitialize();
    failed = FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_CANCELLED);
    if (failed) std::fprintf(stderr, "Export dialog failed: error 0x%lx\n", (unsigned long)hr);
    return chosen;
}
