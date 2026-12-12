// Исполнение действий через границу os.h. Занятие 3.3. См. response.h.
//
// ЭТОТ ФАЙЛ ВЫДАН ГОТОВЫМ. Скопируйте его в `src/` — и дальше он ваш.
//
// Почему выдан. Здесь всё, что в исполнителе нельзя проверить выданными
// сценариями. Три функции действий устроены одинаково: вызвать границу,
// напечатать строку `[ACT]`, по коду возврата прибавить счётчик; формат
// строки прибит эталонами побайтово, а кодов кроме `OS_OK` открытые сценарии
// не дают. `ResolveStart` спрашивает систему, только когда модель не видела
// запуска процесса, а в открытых сценариях она видела все. `Recognize`
// на них не меняет ни одного детекта. Ваше в исполнителе — `Execute`
// в `response.cpp`.
//
// Прочитать всё равно стоит, и в первую очередь `Kill`. Без времени старта он
// границу не зовёт: ноль вместо времени означает «не проверять», и завершён
// был бы тот, у кого номер сейчас.

#include <cstdint>
#include <print>
#include <string>

#include "event.h"
#include "field_traits.h"
#include "fields.h"
#include "os.h"
#include "os_handle.h"
#include "response.h"

namespace nano_edr {
namespace {

// Номер процесса числом: в плане он строка, граница принимает uint32_t.
// Строка, которая не число, даёт ноль, а такого процесса у границы нет.
uint32_t PidNumber(const std::string& text) {
    uint64_t value = 0;
    if (!FieldTraits<uint64_t>::Parse(text, &value)) {
        return 0;
    }
    if (value > 0xFFFFFFFFull) {
        return 0;
    }
    return static_cast<uint32_t>(value);
}

}  // namespace

bool Responder::ResolveStart(const std::string& pid, Timestamp planned, uint64_t* out) {
    if (planned.ms != 0) {
        *out = planned.ms;
        return true;
    }
    auto res = os_->QueryProcess(PidNumber(pid));
    if (!res) {
        return false; 
    }
    
    *out = res->start; 
    return true;
}

void Responder::Kill(const Action& action) {
    uint64_t start = 0;
    if (!ResolveStart(action.pid, action.expected_start, &start)) {
        return;
    }

    auto res = os_->Kill(PidNumber(action.pid), start);

    if (!res) {
        switch (res.error().kind) {
            case OsErrorKind::kNoSuchProcess: ++stats_.kill_gone; break;
            case OsErrorKind::kPidReused:     ++stats_.kill_reused; break;
            case OsErrorKind::kAccessDenied:  ++stats_.kill_denied; break;
            default: break;
        }
    } else {
        ++stats_.killed;
    }

    std::print("[ACT] kill pid={} start={} {}\n", 
               action.pid, start, OutcomeText(res));
}

void Responder::MoveToQuarantine(const Action& action) {
    auto res = os_->MoveFile(action.path, action.to);

    if (!res) {
        switch (res.error().kind) {
            case OsErrorKind::kNoSuchFile: ++stats_.file_gone; break;
            case OsErrorKind::kBusy:       ++stats_.file_busy; break;
            case OsErrorKind::kAccessDenied: ++stats_.file_denied; break;
            default: break;
        }
    } else {
        ++stats_.quarantined;
    }

    std::print("[ACT] quarantine {} -> {} {}\n", 
               action.path, action.to, OutcomeText(res));
}

void Responder::Delete(const Action& action) {
    auto res = os_->DeleteFile(action.path);

    if (!res) {
        switch (res.error().kind) {
            case OsErrorKind::kNoSuchFile: ++stats_.file_gone; break;
            case OsErrorKind::kBusy:       ++stats_.file_busy; break;
            case OsErrorKind::kAccessDenied: ++stats_.file_denied; break;
            default: break;
        }
    } else {
        ++stats_.deleted;
    }

    std::print("[ACT] delete {} {}\n", action.path, OutcomeText(res));
}

bool Responder::Recognize(const Event& event) {
    // Поле actor есть только у process_end процесса, который завершили мы.
    // В нём наш собственный номер: os.h его иначе не сообщает.
    const std::string* actor = FindField(event, "actor");
    if (actor != nullptr && !actor->empty()) {
        if (self_pid_.empty()) {
            self_pid_ = *actor;
        }
        ++stats_.own_events;
        return true;
    }

    // Перенос и удаление файла приходят событиями с нашим номером в pid.
    if (!self_pid_.empty() && event.pid() == self_pid_) {
        ++stats_.own_events;
        return true;
    }

    return false;
}

}  // namespace nano_edr
