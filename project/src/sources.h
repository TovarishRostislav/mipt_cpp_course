#pragma once

#include <fstream>
#include <string>

#include "event_source.h"
#include "os_handle.h"

namespace nano_edr {

class OsSource : public IEventSource {
 public:
    explicit OsSource(OsHandle handle) : handle_(std::move(handle)) {}
    void Run(IEventHandler* handler) override;
    OsHandle* os() override { return &handle_; }
 private:
    static void Trampoline(const os_event* event, void* ctx) noexcept;
    OsHandle handle_;
};

class OsSource : public IEventSource{
 public:
    explicit OsSource(const std::string& config_path);
    void Run(IEventHandler* handler) override;
    OsHandle* os() override { return &handle_; }

 private:
 static void Trampoline(const os_event* event, void* ctx) noexcept;
    OsHandle handle_;
};

    

}
 