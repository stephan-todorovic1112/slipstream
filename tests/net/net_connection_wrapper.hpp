#pragma once
#include <unistd.h>

class NetConnectionWrapper {
private:
    int file_descriptor;
public:
    explicit NetConnectionWrapper(const int fd) : file_descriptor(fd) {}
    NetConnectionWrapper(const NetConnectionWrapper&) = delete;
    NetConnectionWrapper& operator=(const NetConnectionWrapper&) = delete;
    ~NetConnectionWrapper() {
        if (file_descriptor != -1) {
            close(file_descriptor);
        }
    }

    [[nodiscard]] int Get() const noexcept { return file_descriptor; }
};
