#include <stdexcept>
#include <string>
#include <iostream>
#include <utility>

#include "alert_sink.h"
#include "dedup_sink.h"
#include "detection.h"

namespace nano_edr {

void ConsoleSink::operator()(const Detection& detection) const {
    std::cout << ToString(detection) << '\n';
}

FileSink::FileSink(const std::string& path) : out_(path) {
    if (!out_.is_open()) {
        throw std::runtime_error("не удалось открыть файл: " + path);
    }
}

void FileSink::operator()(const Detection& detection) {
    out_ << ToString(detection) << '\n';
}

void CountingSink::operator()(const Detection& detection) const {
    if (counter_ != nullptr) {
        counter_->total++;
        // Если в 4.1 структура SeenAlert все еще нужна, оставляем её
        counter_->seen.push_back(SeenAlert{
            detection.rule, 
            detection.severity,
            detection.ts, 
            detection.pid,
            detection.actions
        });
    }
}

void FanOutSink::Add(AlertSink sink) {
    sinks_.push_back(std::move(sink));
}

void FanOutSink::operator()(const Detection& detection) const {
    for (const auto& sink : sinks_) {
        sink(detection);
    }
}


DedupSink::DedupSink(AlertSink inner, uint64_t period_ms, std::size_t* suppressed)
    : inner_(std::move(inner)), 
      period_ms_(period_ms), 
      suppressed_(suppressed) {}

void DedupSink::operator()(const Detection& detection) const {
    if (period_ms_ == 0) {
        inner_(detection);
        return;
    }
    
    const DedupKey key{detection.rule, detection.pid};
    auto it = seen_times_.find(key);
    
    if (it != seen_times_.end()) {
        if (detection.ts.ms - it->second <= period_ms_) {
            if (suppressed_ != nullptr) {
                ++(*suppressed_);
            }
            return;
        }
        it->second = detection.ts.ms; 
    } else {
        seen_times_[key] = detection.ts.ms; 
    }
    
    inner_(detection);
}

}