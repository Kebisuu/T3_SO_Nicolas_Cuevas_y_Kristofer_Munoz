#ifndef DISK_H
#define DISK_H

#include "types.h"
#include <cstddef>
#include <vector>

class Disk {
public:
    Disk(size_t disk_size_mb, size_t block_size_kb);

    size_t getTotalBlocks() const;
    size_t getFreeBlocksCount() const;
    size_t getOccupiedBlocksCount() const;
    size_t getBlockSizeBytes() const;
    size_t getBlockSizeKB() const;
    size_t getDiskSizeMB() const;

    bool isBlockFree(size_t index) const;
    void printSummary() const;

private:
    size_t disk_size_mb_;
    size_t block_size_kb_;
    size_t block_size_bytes_;
    size_t total_blocks_;
    size_t free_blocks_;
    std::vector<Block> blocks_;
};

#endif // DISK_H