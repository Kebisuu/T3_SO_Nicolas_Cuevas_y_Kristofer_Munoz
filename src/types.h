#ifndef TYPES_H
#define TYPES_H

#include <cstddef>
#include <string>
#include <vector>

constexpr size_t POINTER_SIZE_BYTES = 4; // 4 bytes por puntero a bloque (32 bits)

enum class AllocationMode {
    CONTIGUOUS = 1,
    LINKED = 2,
    INDEXED = 3
};

struct SimulationConfig {
    size_t disk_size_mb = 0;
    size_t block_size_kb = 0;
    AllocationMode mode = AllocationMode::CONTIGUOUS;
    size_t min_file_kb = 0;
    size_t max_file_kb = 0;
};

enum class BlockType {
    FREE,
    DATA,
    INDEX
};

struct Block {
    bool occupied = false;
    int file_id = -1;
    BlockType type = BlockType::FREE;
    int next_block = -1;             // Puntero al siguiente bloque (enlazada / indices encadenados)
    std::vector<int> index_pointers; // Punteros a bloques de datos (indexada)
};

struct FileEntry {
    int id = -1;
    std::string name;
    size_t size_kb = 0;
    size_t size_bytes = 0;
    int start_block = -1;              // Bloque inicial (contigua y enlazada)
    int index_block = -1;              // Bloque indice principal (indexada)
    std::vector<int> allocated_blocks; // Seguimiento de todos los bloques fisicos usados
};

inline std::string modeToString(AllocationMode mode) {
    switch (mode) {
        case AllocationMode::CONTIGUOUS: return "Contigua";
        case AllocationMode::LINKED:     return "Enlazada";
        case AllocationMode::INDEXED:    return "Indexada";
    }
    return "Desconocido";
}

#endif // TYPES_H