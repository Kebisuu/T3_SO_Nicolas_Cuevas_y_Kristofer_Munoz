#include "disk.h"
#include "types.h"
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

long long readIntegerInRange(const std::string& prompt, long long min_val, long long max_val) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cerr << "\nEntrada cerrada inesperadamente. Saliendo.\n";
            std::exit(1);
        }

        std::istringstream iss(line);
        long long value = 0;
        char extra = '\0';
        if (!(iss >> value) || (iss >> extra)) {
            std::cout << "  [Error] Ingresa un numero entero valido.\n";
            continue;
        }
        if (value < min_val || value > max_val) {
            std::cout << "  [Error] El valor debe estar entre " << min_val
                      << " y " << max_val << ".\n";
            continue;
        }
        return value;
    }
}

SimulationConfig readConfig() {
    SimulationConfig cfg;
    std::cout << "==============================================\n"
              << "  Simulador de Asignacion de Archivos (SO)\n"
              << "==============================================\n\n";

    long long disk_mb = readIntegerInRange("1. Tamano del disco en MB (ej: 10): ", 1, 4096);
    cfg.disk_size_mb = static_cast<size_t>(disk_mb);

    long long disk_kb = disk_mb * 1024;
    long long max_block_kb = disk_kb / 2;
    long long block_kb = readIntegerInRange(
        "2. Tamano de cada bloque en KB (ej: 4, 8, 16): ", 1, max_block_kb
    );
    cfg.block_size_kb = static_cast<size_t>(block_kb);

    std::cout << "\n3. Selecciona el mecanismo de asignacion:\n"
              << "   [1] Contigua\n"
              << "   [2] Enlazada\n"
              << "   [3] Indexada\n";
    long long mode_opt = readIntegerInRange("   Opcion (1-3): ", 1, 3);
    cfg.mode = static_cast<AllocationMode>(mode_opt);

    std::cout << "\n4. Rango de tamano de archivos (en KB):\n";
    long long min_kb = readIntegerInRange("   Tamano minimo en KB (ej: 10): ", 1, disk_kb);
    long long max_kb = readIntegerInRange("   Tamano maximo en KB (ej: 200): ", min_kb, disk_kb);
    cfg.min_file_kb = static_cast<size_t>(min_kb);
    cfg.max_file_kb = static_cast<size_t>(max_kb);

    return cfg;
}

int main() {
    SimulationConfig config = readConfig();
    Disk disk(config.disk_size_mb, config.block_size_kb);

    std::cout << "\n--- Configuracion cargada ---\n"
              << "Mecanismo:         " << modeToString(config.mode) << "\n"
              << "Rango de archivos: " << config.min_file_kb << " KB - "
              << config.max_file_kb << " KB\n";

    disk.printSummary();
    // Prueba rapida del Paso 3 (se reemplazara por el simulador en el Paso 4)
    auto a1 = disk.allocateFile(1, config.min_file_kb, config.mode);
    auto a2 = disk.allocateFile(2, config.max_file_kb, config.mode);
    auto a3 = disk.allocateFile(3, config.min_file_kb, config.mode);

    std::cout << "\n[Prueba Paso 3] Creados 3 archivos. Bloques ocupados: "
              << disk.getOccupiedBlocksCount() << "\n";

    if (a2.success) {
        size_t test_offset = (a2.file.size_bytes > 0) ? (a2.file.size_bytes - 1) : 0;
        auto acc = disk.accessFile(2, test_offset, config.mode);
        std::cout << "Acceso al ultimo byte de " << acc.file_name
                  << " (offset " << acc.logical_offset << " B) -> bloque logico "
                  << acc.logical_block << ", bloque fisico " << acc.physical_block
                  << ", accesos necesarios: " << acc.accesses << "\n";
    }

    disk.deleteFile(2);
    std::cout << "Tras eliminar archivo_2 -> Bloques ocupados: " << disk.getOccupiedBlocksCount()
              << " | Huecos libres: " << disk.getFreeHolesCount()
              << " | Fragmentacion externa: "
              << disk.getExternalFragmentationPercent(config.mode) << "%\n";
    return 0;
    
}
