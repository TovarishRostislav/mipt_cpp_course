#pragma once

#include <fstream>
#include <string>

#include "event_source.h"
#include "os_handle.h"
#include <utility> 

namespace nano_edr {

class FileSource : public IEventSource {
 public:
    explicit FileSource(const std::string& path);
    void Run(IEventHandler* handler) override;

 private:
    std::string path_;
    std::ifstream log_;
};

class OsSource : public IEventSource{
 public:
    explicit OsSource(OsHandle handle) : handle_(std::move(handle)) {}
    
    void Run(IEventHandler* handler) override;
    OsHandle* os() override { return &handle_; }

 private:
    static void Trampoline(const os_event* event, void* ctx) noexcept;
    OsHandle handle_;
};

    

}
 