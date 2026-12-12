#include "entity_model.h"
#include "fields.h"
#include <algorithm>
#include <ranges>

namespace nano_edr {

void EntityModel::Observe(const Event& event) {
    if (!event.pid().empty()) {
        ProcessRecord* proc = MutableProcess(event.pid());
        proc->pid = event.pid();
        
        if (event.event_type() == EventType::kProcessStart) {
            const std::string* ppid = FindField(event, "ppid");
            if (ppid) proc->ppid = *ppid;
            const std::string* image = FindField(event, "image");
            if (image) proc->image = *image;
            const std::string* cmdline = FindField(event, "cmdline");
            if (cmdline) proc->cmdline = *cmdline;
            proc->start = event.ts();
            proc->alive = true;
        }
        
        if (event.event_type() == EventType::kProcessEnd) {
            proc->alive = false;
        }
    }

    if (event.event_type() == EventType::kFileCreate || 
        event.event_type() == EventType::kFileWrite || 
        event.event_type() == EventType::kFileMove) {
        
        if (event.event_type() == EventType::kFileMove) {
            // Ищем "path", а если нет — "from" (на всякий случай)
            const std::string* from = FindField(event, "path");
            if (!from) from = FindField(event, "from");
            
            if (from && !from->empty()) {
                FileRecord* f = MutableFile(*from);
                f->deleted = true;
                f->path = *from; 
            }
            
            const std::string* to = FindField(event, "to");
            if (to && !to->empty()) {
                FileRecord* file = MutableFile(*to);
                file->path = *to;
                file->creator_pid = event.pid();
                file->writer_pid = event.pid();
                file->from_move = true;
                file->last_write = event.ts();
            }
        } else {
            const std::string* path = FindField(event, "path");
            if (path && !path->empty()) {
                FileRecord* file = MutableFile(*path);
                file->path = *path;
                if (event.event_type() == EventType::kFileCreate) {
                    file->creator_pid = event.pid();
                    file->from_move = false;
                }
                file->writer_pid = event.pid();
                file->last_write = event.ts();
            }
        }
    }
    else if (event.event_type() == EventType::kFileDelete) {
        const std::string* path = FindField(event, "path");
        if (path && !path->empty()) {
            auto it = files_.find(*path);
            if (it != files_.end()) it->second.deleted = true;
        }
    }
}

ProcessRecord* EntityModel::MutableProcess(const std::string& pid) {
    return &processes_[pid];
}

FileRecord* EntityModel::MutableFile(const std::string& path) {
    return &files_[path];
}

const ProcessRecord* EntityModel::FindProcess(const std::string& pid) const {
    auto it = processes_.find(pid);
    return it != processes_.end() ? &it->second : nullptr;
}

const FileRecord* EntityModel::FindFile(const std::string& path) const {
    auto it = files_.find(path);
    return it != files_.end() ? &it->second : nullptr;
}

std::vector<std::string> EntityModel::GetAncestorChain(const std::string& pid) const {
    std::vector<std::string> chain;
    const ProcessRecord* current = FindProcess(pid);
    
    while (current != nullptr) {
        if (std::ranges::find(chain, current->pid) != chain.end()) break; 
        chain.push_back(current->pid);
        if (current->ppid.empty()) break;
        current = FindProcess(current->ppid);
    }
    
    return chain;
}

std::vector<std::string> EntityModel::GetProcessTree(const std::string& pid) const {
    if (FindProcess(pid) == nullptr) {
        return {}; 
    }
    
    std::vector<std::string> tree;
    tree.push_back(pid);
    
    for (std::size_t i = 0; i < tree.size() && tree.size() < 100; ++i) {
        std::vector<const ProcessRecord*> children;
        for (const auto& [child_pid, record] : processes_) {
            if (record.ppid == tree[i]) {
                if (std::ranges::find(tree, child_pid) == tree.end()) {
                    children.push_back(&record);
                }
            }
        }

        std::ranges::sort(children, [](const ProcessRecord* a, const ProcessRecord* b) {
            if (a->start.ms != b->start.ms) return a->start.ms < b->start.ms;
            return a->pid < b->pid;
        });

        for (const ProcessRecord* child : children) {
            tree.push_back(child->pid);
        }
    }
    return tree;
}

std::vector<std::string> EntityModel::GetFilesCreatedBy(const std::string& pid, bool brought_only) const {
    std::vector<std::string> paths;
    for (const auto& [path, file] : files_) {
        if (file.creator_pid != pid) continue;
        if (brought_only && file.from_move) continue;
        paths.push_back(path);
    }
    std::ranges::sort(paths);
    return paths;
}

const FileRecord* EntityModel::FindSpawnSource(const std::string& pid) const {
    const ProcessRecord* proc = FindProcess(pid);
    if (proc == nullptr || proc->cmdline.empty()) return nullptr;
    
    const FileRecord* best = nullptr;
    for (const auto& [path, record] : files_) {
        if (!record.deleted && proc->cmdline.find(path) != std::string::npos) {
            if (best == nullptr || record.last_write.ms > best->last_write.ms ||
                (record.last_write.ms == best->last_write.ms && path < best->path)) {
                best = &record;
            }
        }
    }
    return best;
}

std::string EntityModel::DescribeChain(const std::string& pid) const {
    std::vector<std::string> chain = GetAncestorChain(pid);
    std::string result;
    
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        if (it != chain.rbegin()) result += ">";
        result += *it;
        
        const ProcessRecord* p = FindProcess(*it);
        if (p != nullptr && !p->image.empty()) {
            std::string img = p->image;
            size_t pos = img.find_last_of("\\/");
            if (pos != std::string::npos) img = img.substr(pos + 1);
            result += "(" + img + ")";
        }
    }
    return result;
}

} 