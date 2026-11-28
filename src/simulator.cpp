#include "simulator.h"
#include <iomanip>
#include <iostream>
#include <random>
#include <thread>

Simulator::Simulator(Disk& disk, const SimulationConfig& config)
    : disk_(disk),
      config_(config),
      running_(false),
      next_file_id_(1) {}

double Simulator::elapsedSeconds() const {
    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<double> diff = now - start_time_;
    return diff.count();
}

void Simulator::run() {
    running_.store(true);
    start_time_ = std::chrono::steady_clock::now();

    std::cout << "\n>>> Iniciando simulacion en modo " << modeToString(config_.mode)
              << " <<<\n"
              << "    - Creacion de archivos: cada 2 s\n"
              << "    - Eliminacion aleatoria: desde los 30 s, cada 5 s\n"
              << "    - Accesos logicos:       desde los 30 s, cada 5 s\n\n";

    std::thread t_creator(&Simulator::creatorLoop, this);
    std::thread t_deleter(&Simulator::deleterLoop, this);
    std::thread t_access(&Simulator::accessLoop, this);

    t_creator.join();
    t_deleter.join();
    t_access.join();

    stats_.elapsed_seconds = elapsedSeconds();
    printFinalReport();
}

void Simulator::creatorLoop() {
    std::mt19937 rng(std::random_device{}() ^ 0x1111u);
    std::uniform_int_distribution<size_t> size_dist(config_.min_file_kb, config_.max_file_kb);

    std::unique_lock<std::mutex> lock(mtx_);
    while (running_.load()) {
        size_t size_kb = size_dist(rng);
        int candidate_id = next_file_id_;
        AllocResult res = disk_.allocateFile(candidate_id, size_kb, config_.mode);

        if (res.success) {
            ++next_file_id_;
            ++stats_.files_created;
            std::cout << "[t=" << std::fixed << std::setprecision(1) << elapsedSeconds()
                      << "s] [CREADOR]    " << res.file.name << " creado ("
                      << size_kb << " KB, " << res.file.allocated_blocks.size()
                      << " bloques) | Libres: " << disk_.getFreeBlocksCount()
                      << "/" << disk_.getTotalBlocks() << "\n";
        } else {
            stats_.failed_file_size_kb = size_kb;
            if (res.reason == AllocFailureReason::EXTERNAL_FRAGMENTATION) {
                stats_.stop_reason =
                    "Fragmentacion externa (hay " + std::to_string(disk_.getFreeBlocksCount()) +
                    " bloques libres en total, pero el mayor hueco contiguo es de " +
                    std::to_string(disk_.getLargestFreeHole()) + " bloques)";
            } else {
                stats_.stop_reason =
                    "Disco lleno (espacio libre insuficiente para asignar " +
                    std::to_string(size_kb) + " KB)";
            }

            std::cout << "\n[t=" << std::fixed << std::setprecision(1) << elapsedSeconds()
                      << "s] [TERMINO]    Fallo al asignar archivo de " << size_kb << " KB.\n"
                      << "                  Motivo: " << stats_.stop_reason << "\n";

            running_.store(false);
            cv_.notify_all();
            break;
        }

        if (cv_.wait_for(lock, std::chrono::seconds(2),
                         [this]() { return !running_.load(); })) {
            break;
        }
    }
}

void Simulator::deleterLoop() {
    std::mt19937 rng(std::random_device{}() ^ 0x2222u);

    std::unique_lock<std::mutex> lock(mtx_);
    if (cv_.wait_for(lock, std::chrono::seconds(30),
                     [this]() { return !running_.load(); })) {
        return;
    }

    while (running_.load()) {
        const auto& files = disk_.getFiles();
        if (!files.empty()) {
            std::uniform_int_distribution<size_t> idx_dist(0, files.size() - 1);
            int target_id = files[idx_dist(rng)].id;
            FileEntry deleted_info;

            if (disk_.deleteFile(target_id, &deleted_info)) {
                ++stats_.files_deleted;
                std::cout << "[t=" << std::fixed << std::setprecision(1) << elapsedSeconds()
                          << "s] [ELIMINADOR] " << deleted_info.name
                          << " eliminado (" << deleted_info.size_kb << " KB) | Libres: "
                          << disk_.getFreeBlocksCount() << "/" << disk_.getTotalBlocks() << "\n";
            }
        }

        if (cv_.wait_for(lock, std::chrono::seconds(5),
                         [this]() { return !running_.load(); })) {
            break;
        }
    }
}

void Simulator::accessLoop() {
    std::mt19937 rng(std::random_device{}() ^ 0x3333u);

    std::unique_lock<std::mutex> lock(mtx_);
    if (cv_.wait_for(lock, std::chrono::seconds(30),
                     [this]() { return !running_.load(); })) {
        return;
    }

    while (running_.load()) {
        const auto& files = disk_.getFiles();
        if (!files.empty()) {
            std::uniform_int_distribution<size_t> idx_dist(0, files.size() - 1);
            const FileEntry& target = files[idx_dist(rng)];

            if (target.size_bytes > 0) {
                std::uniform_int_distribution<size_t> offset_dist(0, target.size_bytes - 1);
                size_t logical_offset = offset_dist(rng);
                AccessResult acc = disk_.accessFile(target.id, logical_offset, config_.mode);

                if (acc.success) {
                    ++stats_.logical_accesses;
                    stats_.physical_accesses += acc.accesses;

                    std::cout << "[t=" << std::fixed << std::setprecision(1) << elapsedSeconds()
                              << "s] [ACCESO]     " << acc.file_name
                              << " (offset " << acc.logical_offset << " B -> bloque logico "
                              << acc.logical_block << ", fisico " << acc.physical_block
                              << ") | " << acc.accesses << " acceso(s) fisico(s)\n";
                }
            }
        }

        if (cv_.wait_for(lock, std::chrono::seconds(5),
                         [this]() { return !running_.load(); })) {
            break;
        }
    }
}

const SimulationStats& Simulator::getStats() const {
    return stats_;
}

void Simulator::printFinalReport() const {
    size_t total_blocks = disk_.getTotalBlocks();
    size_t occupied_blocks = disk_.getOccupiedBlocksCount();
    size_t free_blocks = disk_.getFreeBlocksCount();
    size_t block_bytes = disk_.getBlockSizeBytes();
    double usage_pct = disk_.getUsagePercent();

    const auto& active_files = disk_.getFiles();
    size_t total_allocated_bytes = 0;
    size_t total_user_bytes = 0;
    size_t total_pointer_bytes = 0;

    for (const auto& f : active_files) {
        total_allocated_bytes += f.allocated_blocks.size() * block_bytes;
        total_user_bytes += f.size_bytes;

        if (config_.mode == AllocationMode::LINKED) {
            total_pointer_bytes += f.data_blocks_count * POINTER_SIZE_BYTES;
        } else if (config_.mode == AllocationMode::INDEXED) {
            size_t chain_ptrs = (f.overhead_blocks_count > 0) ? (f.overhead_blocks_count - 1) : 0;
            total_pointer_bytes += (f.data_blocks_count + chain_ptrs) * POINTER_SIZE_BYTES;
        }
    }

    size_t used_with_meta = total_user_bytes + total_pointer_bytes;
    size_t internal_frag_bytes = (total_allocated_bytes > used_with_meta)
        ? (total_allocated_bytes - used_with_meta)
        : 0;
    double internal_frag_kb = static_cast<double>(internal_frag_bytes) / 1024.0;
    double internal_frag_pct = (total_allocated_bytes > 0)
        ? (static_cast<double>(internal_frag_bytes) * 100.0 /
           static_cast<double>(total_allocated_bytes))
        : 0.0;

    double external_frag_pct = disk_.getExternalFragmentationPercent(config_.mode);
    size_t largest_hole = disk_.getLargestFreeHole();
    size_t free_holes = disk_.getFreeHolesCount();

    double avg_physical = (stats_.logical_accesses > 0)
        ? (static_cast<double>(stats_.physical_accesses) /
           static_cast<double>(stats_.logical_accesses))
        : 0.0;

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "\n==========================================================\n"
              << "               REPORTE FINAL DE SIMULACION\n"
              << "==========================================================\n"
              << "Parametros:\n"
              << "  Mecanismo de asignacion:   " << modeToString(config_.mode) << "\n"
              << "  Tamano del disco:          " << config_.disk_size_mb << " MB ("
              << total_blocks << " bloques de " << config_.block_size_kb << " KB)\n"
              << "  Rango de archivos:         " << config_.min_file_kb << " KB - "
              << config_.max_file_kb << " KB\n"
              << "  Duracion total:            " << stats_.elapsed_seconds << " s\n"
              << "  Archivo que detuvo sim.:   " << stats_.failed_file_size_kb << " KB\n"
              << "  Motivo de termino:         " << stats_.stop_reason << "\n"
              << "----------------------------------------------------------\n"
              << "Actividad de archivos:\n"
              << "  Archivos creados:          " << stats_.files_created << "\n"
              << "  Archivos eliminados:       " << stats_.files_deleted << "\n"
              << "  Archivos activos al final: " << active_files.size() << "\n"
              << "----------------------------------------------------------\n"
              << "Uso de disco y fragmentacion:\n"
              << "  Bloques ocupados:          " << occupied_blocks << "/" << total_blocks
              << " (" << usage_pct << "%)\n"
              << "  Bloques libres:            " << free_blocks << " (en "
              << free_holes << " hueco(s), mayor: " << largest_hole << " bloques)\n"
              << "  Overhead punteros/indices: " << total_pointer_bytes << " bytes\n"
              << "  Fragmentacion interna:     " << internal_frag_bytes << " bytes ("
              << internal_frag_kb << " KB | " << internal_frag_pct << "% del espacio asignado)\n"
              << "  Fragmentacion externa:     " << external_frag_pct << "%\n"
              << "----------------------------------------------------------\n"
              << "Rendimiento de accesos:\n"
              << "  Accesos logicos totales:   " << stats_.logical_accesses << "\n"
              << "  Accesos fisicos totales:   " << stats_.physical_accesses << "\n"
              << "  Promedio fisicos/logico:   " << avg_physical << "\n"
              << "==========================================================\n";
}
