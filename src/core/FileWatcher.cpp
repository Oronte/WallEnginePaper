#include "core/FileWatcher.h"

#include <algorithm>
#include <string>

namespace lwe {
namespace {

constexpr DWORD kBufferBytes = 16 * 1024;
constexpr DWORD kFilter = FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE;

}  // namespace

FileWatcher::~FileWatcher() {
    Stop();
}

bool FileWatcher::Watch(const std::filesystem::path& directory) {
    Stop();
    HANDLE handle = CreateFileW(directory.c_str(), FILE_LIST_DIRECTORY,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    directory_.reset(handle);
    event_.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    buffer_ = std::make_unique<DWORD[]>(kBufferBytes / sizeof(DWORD));
    path_ = directory;
    if (!event_ || !Issue()) {
        Stop();
        return false;
    }
    return true;
}

bool FileWatcher::Issue() {
    overlapped_ = OVERLAPPED{};
    overlapped_.hEvent = event_.get();
    ResetEvent(event_.get());
    pending_ = ReadDirectoryChangesW(directory_.get(), buffer_.get(), kBufferBytes, FALSE, kFilter, nullptr,
                                     &overlapped_, nullptr) != FALSE;
    return pending_;
}

void FileWatcher::Stop() {
    if (directory_ && pending_) {
        CancelIoEx(directory_.get(), &overlapped_);
        DWORD bytes = 0;
        GetOverlappedResult(directory_.get(), &overlapped_, &bytes, TRUE);  // attendre l'annulation
    }
    pending_ = false;
    directory_.reset();
    event_.reset();
    buffer_.reset();
    path_.clear();
}

std::vector<std::filesystem::path> FileWatcher::Poll() {
    std::vector<std::filesystem::path> changed;
    if (!directory_ || !pending_) {
        return changed;
    }
    DWORD bytes = 0;
    if (!GetOverlappedResult(directory_.get(), &overlapped_, &bytes, FALSE)) {
        if (GetLastError() != ERROR_IO_INCOMPLETE) {
            Issue();  // erreur (dossier supprime ?) : on retente
        }
        return changed;
    }
    if (bytes == 0) {
        // Debordement du tampon : on ne sait pas quoi ; signale le dossier entier.
        changed.emplace_back();
    } else {
        const auto* base = reinterpret_cast<const std::byte*>(buffer_.get());
        size_t offset = 0;
        while (offset < bytes) {
            const auto* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(base + offset);
            if (info->Action != FILE_ACTION_REMOVED && info->Action != FILE_ACTION_RENAMED_OLD_NAME) {
                std::filesystem::path name(std::wstring(info->FileName, info->FileNameLength / sizeof(wchar_t)));
                if (std::find(changed.begin(), changed.end(), name) == changed.end()) {
                    changed.push_back(std::move(name));
                }
            }
            if (info->NextEntryOffset == 0) {
                break;
            }
            offset += info->NextEntryOffset;
        }
    }
    Issue();
    return changed;
}

}  // namespace lwe
