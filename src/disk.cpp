#include "disk.h"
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

bool Disk::isBlockFree(size_t index) const {
    if (index >= total_blocks_) return false;
    return !blocks_[index].occupied;
}

void Disk::printSummary() const {
    double usage_pct = (total_blocks_ > 0)
        ? (static_cast<double>(getOccupiedBlocksCount()) * 100.0 / static_cast<double>(total_blocks_))
        : 0.0;

    std::cout << "\n=== Estado del Disco ===\n"
              << "Tamano total:      " << disk_size_mb_ << " MB (" << (disk_size_mb_ * 1024) << " KB)\n"
              << "Tamano de bloque:  " << block_size_kb_ << " KB (" << block_size_bytes_ << " bytes)\n"
              << "Total de bloques:  " << total_blocks_ << "\n"
              << "Bloques libres:    " << free_blocks_ << "\n"
              << "Bloques ocupados:  " << getOccupiedBlocksCount() << " (" << usage_pct << "%)\n"
              << "========================\n";
}