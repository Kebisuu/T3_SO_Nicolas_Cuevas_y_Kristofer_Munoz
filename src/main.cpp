#include "disk.h"
#include "simulator.h"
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

    Simulator simulator(disk, config);
    simulator.run();

    return 0;
}
