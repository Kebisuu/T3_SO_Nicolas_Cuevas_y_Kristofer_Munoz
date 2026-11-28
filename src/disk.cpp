#include "disk.h"
#include <algorithm>
#include <iomanip>
#include <iostream>

Disk::Disk(size_t disk_size_mb, size_t block_size_kb)
    : disk_size_mb_(disk_size_mb),
      block_size_kb_(block_size_kb),
      block_size_bytes_(block_size_kb * 1024),
      total_blocks_((disk_size_mb * 1024) / block_size_kb),
      free_blocks_(total_blocks_),
      blocks_(total_blocks_) {}

size_t Disk::getTotalBlocks() const { return total_blocks_; }
size_t Disk::getFreeBlocksCount() const { return free_blocks_; }
size_t Disk::getOccupiedBlocksCount() const { return total_blocks_ - free_blocks_; }
size_t Disk::getBlockSizeBytes() const { return block_size_bytes_; }
size_t Disk::getBlockSizeKB() const { return block_size_kb_; }
size_t Disk::getDiskSizeMB() const { return disk_size_mb_; }

double Disk::getUsagePercent() const {
    if (total_blocks_ == 0) return 0.0;
    return (static_cast<double>(getOccupiedBlocksCount()) * 100.0) /
           static_cast<double>(total_blocks_);
}

bool Disk::isBlockFree(size_t index) const {
    if (index >= total_blocks_) return false;
    return !blocks_[index].occupied;
}

const std::vector<FileEntry>& Disk::getFiles() const {
    return files_;
}

const FileEntry* Disk::findFile(int file_id) const {
    for (const auto& f : files_) {
        if (f.id == file_id) return &f;
    }
    return nullptr;
}

AllocResult Disk::allocateFile(int file_id, size_t size_kb, AllocationMode mode) {
    switch (mode) {
        case AllocationMode::CONTIGUOUS:
            return allocateContiguous(file_id, size_kb);
        case AllocationMode::LINKED:
            return allocateLinked(file_id, size_kb);
        case AllocationMode::INDEXED:
            return allocateIndexed(file_id, size_kb);
    }
    return {};
}

AllocResult Disk::allocateContiguous(int file_id, size_t size_kb) {
    AllocResult res;
    size_t file_bytes = size_kb * 1024;
    size_t needed = (file_bytes + block_size_bytes_ - 1) / block_size_bytes_;
    if (needed == 0) needed = 1;

    if (free_blocks_ < needed) {
        res.reason = AllocFailureReason::NO_SPACE;
        return res;
    }

    // Busqueda First-Fit de bloques contiguos
    size_t run = 0;
    size_t start_idx = total_blocks_;
    for (size_t i = 0; i < total_blocks_; ++i) {
        if (!blocks_[i].occupied) {
            ++run;
            if (run == needed) {
                start_idx = i + 1 - needed;
                break;
            }
        } else {
            run = 0;
        }
    }

    if (start_idx == total_blocks_) {
        // Hay suficientes bloques libres en total, pero no contiguos
        res.reason = AllocFailureReason::EXTERNAL_FRAGMENTATION;
        return res;
    }

    FileEntry entry;
    entry.id = file_id;
    entry.name = "archivo_" + std::to_string(file_id);
    entry.size_kb = size_kb;
    entry.size_bytes = file_bytes;
    entry.start_block = static_cast<int>(start_idx);
    entry.data_blocks_count = needed;
    entry.overhead_blocks_count = 0;
    entry.allocated_blocks.reserve(needed);

    for (size_t i = start_idx; i < start_idx + needed; ++i) {
        blocks_[i].occupied = true;
        blocks_[i].file_id = file_id;
        blocks_[i].type = BlockType::DATA;
        blocks_[i].next_block = -1;
        entry.allocated_blocks.push_back(static_cast<int>(i));
    }

    free_blocks_ -= needed;
    files_.push_back(entry);

    res.success = true;
    res.file = entry;
    return res;
}

AllocResult Disk::allocateLinked(int file_id, size_t size_kb) {
    AllocResult res;
    if (block_size_bytes_ <= POINTER_SIZE_BYTES) {
        res.reason = AllocFailureReason::NO_SPACE;
        return res;
    }

    // Cada bloque descuenta el espacio ocupado por el puntero al siguiente bloque
    size_t usable_bytes = block_size_bytes_ - POINTER_SIZE_BYTES;
    size_t file_bytes = size_kb * 1024;
    size_t needed = (file_bytes + usable_bytes - 1) / usable_bytes;
    if (needed == 0) needed = 1;

    if (free_blocks_ < needed) {
        res.reason = AllocFailureReason::NO_SPACE;
        return res;
    }

    std::vector<int> chosen;
    chosen.reserve(needed);
    for (size_t i = 0; i < total_blocks_ && chosen.size() < needed; ++i) {
        if (!blocks_[i].occupied) {
            chosen.push_back(static_cast<int>(i));
        }
    }

    for (size_t j = 0; j < chosen.size(); ++j) {
        size_t idx = static_cast<size_t>(chosen[j]);
        blocks_[idx].occupied = true;
        blocks_[idx].file_id = file_id;
        blocks_[idx].type = BlockType::DATA;
        blocks_[idx].next_block = (j + 1 < chosen.size()) ? chosen[j + 1] : -1;
    }

    FileEntry entry;
    entry.id = file_id;
    entry.name = "archivo_" + std::to_string(file_id);
    entry.size_kb = size_kb;
    entry.size_bytes = file_bytes;
    entry.start_block = chosen.front();
    entry.data_blocks_count = needed;
    entry.overhead_blocks_count = 0;
    entry.allocated_blocks = chosen;

    free_blocks_ -= needed;
    files_.push_back(entry);

    res.success = true;
    res.file = entry;
    return res;
}

AllocResult Disk::allocateIndexed(int file_id, size_t size_kb) {
    AllocResult res;
    size_t ptrs_per_block = block_size_bytes_ / POINTER_SIZE_BYTES;
    if (ptrs_per_block <= 1) {
        res.reason = AllocFailureReason::NO_SPACE;
        return res;
    }

    // Reservamos 1 puntero por bloque indice para encadenar otro bloque indice si el archivo es grande
    size_t data_ptrs_per_index = ptrs_per_block - 1;
    size_t file_bytes = size_kb * 1024;
    size_t data_blocks_needed = (file_bytes + block_size_bytes_ - 1) / block_size_bytes_;
    if (data_blocks_needed == 0) data_blocks_needed = 1;

    size_t index_blocks_needed =
        (data_blocks_needed + data_ptrs_per_index - 1) / data_ptrs_per_index;
    size_t total_needed = data_blocks_needed + index_blocks_needed;

    if (free_blocks_ < total_needed) {
        res.reason = AllocFailureReason::NO_SPACE;
        return res;
    }

    std::vector<int> chosen;
    chosen.reserve(total_needed);
    for (size_t i = 0; i < total_blocks_ && chosen.size() < total_needed; ++i) {
        if (!blocks_[i].occupied) {
            chosen.push_back(static_cast<int>(i));
        }
    }

    // Los primeros bloques elegidos son bloques indice
    for (size_t k = 0; k < index_blocks_needed; ++k) {
        size_t idx = static_cast<size_t>(chosen[k]);
        blocks_[idx].occupied = true;
        blocks_[idx].file_id = file_id;
        blocks_[idx].type = BlockType::INDEX;
        blocks_[idx].next_block =
            (k + 1 < index_blocks_needed) ? chosen[k + 1] : -1;
        blocks_[idx].index_pointers.clear();
    }

    // Los bloques restantes son bloques de datos referenciados desde los bloques indice
    for (size_t d = 0; d < data_blocks_needed; ++d) {
        int data_blk = chosen[index_blocks_needed + d];
        size_t data_idx = static_cast<size_t>(data_blk);
        blocks_[data_idx].occupied = true;
        blocks_[data_idx].file_id = file_id;
        blocks_[data_idx].type = BlockType::DATA;
        blocks_[data_idx].next_block = -1;

        size_t owner_index_pos = d / data_ptrs_per_index;
        size_t owner_index_blk = static_cast<size_t>(chosen[owner_index_pos]);
        blocks_[owner_index_blk].index_pointers.push_back(data_blk);
    }

    FileEntry entry;
    entry.id = file_id;
    entry.name = "archivo_" + std::to_string(file_id);
    entry.size_kb = size_kb;
    entry.size_bytes = file_bytes;
    entry.index_block = chosen.front();
    entry.data_blocks_count = data_blocks_needed;
    entry.overhead_blocks_count = index_blocks_needed;
    entry.allocated_blocks = chosen;

    free_blocks_ -= total_needed;
    files_.push_back(entry);

    res.success = true;
    res.file = entry;
    return res;
}

bool Disk::deleteFile(int file_id, FileEntry* deleted_info) {
    for (auto it = files_.begin(); it != files_.end(); ++it) {
        if (it->id == file_id) {
            if (deleted_info != nullptr) {
                *deleted_info = *it;
            }
            for (int blk : it->allocated_blocks) {
                blocks_[static_cast<size_t>(blk)] = Block{};
                ++free_blocks_;
            }
            files_.erase(it);
            return true;
        }
    }
    return false;
}

AccessResult Disk::accessFile(int file_id, size_t logical_offset_bytes, AllocationMode mode) const {
    AccessResult res;
    const FileEntry* file = findFile(file_id);
    if (file == nullptr || logical_offset_bytes >= file->size_bytes) {
        return res;
    }

    res.file_id = file->id;
    res.file_name = file->name;
    res.logical_offset = logical_offset_bytes;

    if (mode == AllocationMode::CONTIGUOUS) {
        size_t logical_blk = logical_offset_bytes / block_size_bytes_;
        res.logical_block = logical_blk;
        res.physical_block = file->start_block + static_cast<int>(logical_blk);
        res.accesses = 1; // Calculo directo + 1 lectura del bloque de datos
        res.success = true;
        return res;
    }

    if (mode == AllocationMode::LINKED) {
        size_t usable_bytes = block_size_bytes_ - POINTER_SIZE_BYTES;
        size_t logical_blk = logical_offset_bytes / usable_bytes;
        int current = file->start_block;
        size_t accesses = 1;

        for (size_t step = 0; step < logical_blk; ++step) {
            if (current < 0) return res;
            current = blocks_[static_cast<size_t>(current)].next_block;
            ++accesses;
        }
        if (current < 0) return res;

        res.logical_block = logical_blk;
        res.physical_block = current;
        res.accesses = accesses;
        res.success = true;
        return res;
    }

    if (mode == AllocationMode::INDEXED) {
        size_t logical_blk = logical_offset_bytes / block_size_bytes_;
        size_t data_ptrs_per_index = (block_size_bytes_ / POINTER_SIZE_BYTES) - 1;
        size_t index_hops = logical_blk / data_ptrs_per_index;
        size_t slot = logical_blk % data_ptrs_per_index;

        int current_index = file->index_block;
        size_t accesses = 1; // Lectura del primer bloque indice

        for (size_t h = 0; h < index_hops; ++h) {
            if (current_index < 0) return res;
            current_index = blocks_[static_cast<size_t>(current_index)].next_block;
            ++accesses;
        }
        if (current_index < 0) return res;

        const auto& ptrs = blocks_[static_cast<size_t>(current_index)].index_pointers;
        if (slot >= ptrs.size()) return res;

        res.logical_block = logical_blk;
        res.physical_block = ptrs[slot];
        res.accesses = accesses + 1; // +1 lectura del bloque fisico de datos
        res.success = true;
        return res;
    }

    return res;
}

size_t Disk::getLargestFreeHole() const {
    size_t largest = 0;
    size_t current = 0;
    for (size_t i = 0; i < total_blocks_; ++i) {
        if (!blocks_[i].occupied) {
            ++current;
            if (current > largest) largest = current;
        } else {
            current = 0;
        }
    }
    return largest;
}

size_t Disk::getFreeHolesCount() const {
    size_t holes = 0;
    bool in_hole = false;
    for (size_t i = 0; i < total_blocks_; ++i) {
        if (!blocks_[i].occupied) {
            if (!in_hole) {
                ++holes;
                in_hole = true;
            }
        } else {
            in_hole = false;
        }
    }
    return holes;
}

double Disk::getExternalFragmentationPercent(AllocationMode mode) const {
    if (mode != AllocationMode::CONTIGUOUS || free_blocks_ == 0) {
        return 0.0;
    }
    size_t largest = getLargestFreeHole();
    return (1.0 - (static_cast<double>(largest) / static_cast<double>(free_blocks_))) * 100.0;
}

void Disk::printSummary() const {
    std::cout << "\n=== Estado del Disco ===\n"
              << "Tamano total:      " << disk_size_mb_ << " MB (" << (disk_size_mb_ * 1024) << " KB)\n"
              << "Tamano de bloque:  " << block_size_kb_ << " KB (" << block_size_bytes_ << " bytes)\n"
              << "Total de bloques:  " << total_blocks_ << "\n"
              << "Bloques libres:    " << free_blocks_ << "\n"
              << "Bloques ocupados:  " << getOccupiedBlocksCount() << " ("
              << std::fixed << std::setprecision(2) << getUsagePercent() << "%)\n"
              << "========================\n";
}