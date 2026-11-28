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
    double getUsagePercent() const;

    bool isBlockFree(size_t index) const;
    const std::vector<FileEntry>& getFiles() const;

    // Operaciones principales de la simulacion
    AllocResult allocateFile(int file_id, size_t size_kb, AllocationMode mode);
    bool deleteFile(int file_id, FileEntry* deleted_info = nullptr);
    AccessResult accessFile(int file_id, size_t logical_offset_bytes, AllocationMode mode) const;

    // Metricas de fragmentacion externa
    size_t getLargestFreeHole() const;
    size_t getFreeHolesCount() const;
    double getExternalFragmentationPercent(AllocationMode mode) const;

    void printSummary() const;

private:
    AllocResult allocateContiguous(int file_id, size_t size_kb);
    AllocResult allocateLinked(int file_id, size_t size_kb);
    AllocResult allocateIndexed(int file_id, size_t size_kb);
    const FileEntry* findFile(int file_id) const;

    size_t disk_size_mb_;
    size_t block_size_kb_;
    size_t block_size_bytes_;
    size_t total_blocks_;
    size_t free_blocks_;
    std::vector<Block> blocks_;
    std::vector<FileEntry> files_;
};

#endif // DISK_H