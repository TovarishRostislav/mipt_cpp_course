#include "sources.h"

#include <fstream>
#include <stdexcept>
#include <print>

#include "parse.h"

namespace nano_edr {

FileSource::FileSource(const std::string& path) : path_(path), log_(path){
    if(!log_){
        throw std::runtime_error("open error: " + path_);
    }
}
void FileSource::Run(IEventHandler* handler){
    std::string line;
    while (std::getline(log_, line)){
        try {
            if(IsBlankOrComment(line)){
                handler->OnSkipped();
                continue;
            }

            EventParts parts;
            if(!ParseEventParts(line, &parts)){
                handler->OnBroken();
                continue;
            }
            Event event(std::move(parts)); 
            handler->HandleEvent(event);
        } catch (const std::exception& ex){
            std::print(stderr, "skip event: {}\n", ex.what());
            handler->OnBroken();
        } catch (...){
            std::print(stderr, "skip event: неизвестная ошибка\n");
            handler->OnBroken();
        }
    }
}

OsSource::OsSource(const std::string& config_path)
    : handle_(config_path){}

void OsSource::Run(IEventHandler* handler) {
    if (auto res = handle_.Subscribe(&OsSource::Trampoline, handler); !res) {
        throw std::runtime_error(res.error().Message());
    }
    if (auto res = handle_.Start(); !res) {
        throw std::runtime_error(res.error().Message());
    }

    while (true) {
        auto res = handle_.Wait(100);
        if (!res) {
            throw std::runtime_error(res.error().Message());
        }
        if (res.value() == WaitOutcome::kTimeout) {
            handler->OnTick();
            continue;
        }
        if (res.value() == WaitOutcome::kFinished) {
            break;
        }
    }
}

void OsSource::Trampoline(const os_event* ev, void* ctx) noexcept {
    IEventHandler* handler = static_cast<IEventHandler*>(ctx);

    try {
        EventParts parts;
        parts.ts   = std::to_string(ev->ts);
        parts.type = ev->type;
        parts.pid  = (ev->pid == 0) ? std::string{} : std::to_string(ev->pid);
        for (std::size_t i = 0; i < ev->field_count; ++i){
            parts.fields.push_back({ev->fields[i].key, ev->fields[i].value});
        }

        Event event(std::move(parts));
        handler->HandleEvent(event);
    } catch (const std::exception& ex){
        std::print(stderr, "trampoline: {}\n", ex.what());
        handler->OnBroken();
    } catch (...){
        std::print(stderr, "trampoline: undefined error\n");
        handler->OnBroken();
    }
}
}  