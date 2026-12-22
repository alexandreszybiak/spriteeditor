#include "file_dialog.h"
#include <SDL_syswm.h>
#include <commdlg.h>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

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
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (SDL_GetWindowWMInfo(owner, &info)) ofn.hwndOwner = info.info.win.window;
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
