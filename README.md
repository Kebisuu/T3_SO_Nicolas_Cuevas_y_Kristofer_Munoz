# Tarea 3 — Sistemas Operativos: Simulador de Asignación de Archivos

**Universidad Diego Portales** — Escuela de Informática y Telecomunicaciones  
**Integrantes:** Kristofer Muñoz y Nicolas Cuevas  
**Video de demostración:** ` https://drive.google.com/drive/folders/1KneILzxkvPuBefqlkkJ949o2isADDWfk?usp=sharing `

---

## Descripción general

Este proyecto implementa en C++17 (ambiente UNIX) un simulador de gestión de almacenamiento secundario que modela tres técnicas clásicas de asignación de archivos en disco: **contigua**, **enlazada** e **indexada**.

El programa divide lógicamente el disco en bloques, simula de manera periódica y concurrente la creación, eliminación y acceso lógico a archivos, registra tanto la fragmentación interna como la externa y, al llenarse el disco o no poder asignar un nuevo archivo por fragmentación, detiene la simulación de forma controlada y despliega las estadísticas finales.

---

## Requisitos del entorno

* Sistema operativo UNIX (Linux, macOS o WSL en Windows).
* Compilador `g++` con soporte para **C++17** y librería **pthread**.

---

## Estructura del proyecto

```text
.
├── src/
│   ├── types.h          # Estructuras base, constantes y enumeraciones
│   ├── disk.h           # Interfaz de la representación lógica del disco
│   ├── disk.cpp         # Asignación (contigua, enlazada, indexada), accesos y fragmentación
│   ├── simulator.h      # Interfaz del motor de simulación concurrente y estadísticas
│   ├── simulator.cpp    # Hilos periódicos, sincronización y reporte final
│   └── main.cpp         # Lectura/validación de parámetros e inicio de la simulación
├── .gitignore
└── README.md
```

---

## Compilación y ejecución

Desde la raíz del repositorio en una terminal UNIX, compilar utilizando el comando estricto requerido:

```bash
g++ -Wall -Wextra -std=c++17 src/*.cpp -o simulador -lpthread
```

Luego, ejecutar el binario generado:

```bash
./simulador
```

### Parámetros de entrada

Al iniciar, el programa solicita y valida los siguientes datos por entrada estándar:

| Parámetro | Unidad / Rango | Descripción |
| :--- | :--- | :--- |
| **Tamaño del disco** | MB (`1` – `4096`) | Capacidad total del disco simulado. |
| **Tamaño de bloque** | KB (`1` – `disco/2`) | Tamaño de cada bloque lógico del disco. |
| **Mecanismo de asignación** | `1`, `2` o `3` | `1`: Contigua, `2`: Enlazada, `3`: Indexada. |
| **Tamaño mínimo de archivo** | KB (`1` – `disco`) | Límite inferior para el tamaño aleatorio de los archivos. |
| **Tamaño máximo de archivo** | KB (`mínimo` – `disco`) | Límite superior para el tamaño aleatorio de los archivos. |

Todas las entradas se validan contra texto no numérico, valores negativos, cero o rangos inconsistentes.

---

## Funciones implementadas y funcionamiento

1. **Representación lógica del disco (`Disk`)**
   * Divide el disco en `total_blocks = (disk_size_mb * 1024) / block_size_kb` bloques.
   * Mantiene el estado de cada bloque (`FREE`, `DATA`, `INDEX`), el archivo propietario, punteros de enlace o tabla de índices, y el seguimiento completo de bloques asignados a cada archivo activo (`FileEntry`).

2. **Mecanismos de asignación (`allocateFile`)**
   * **Contigua (`allocateContiguous`):** busca el primer segmento libre contiguo suficiente (*First-Fit*). Si existen bloques libres totales suficientes pero no contiguos, retorna error por fragmentación externa (`EXTERNAL_FRAGMENTATION`).
   * **Enlazada (`allocateLinked`):** asigna bloques libres dispersos enlazándolos mediante `next_block`, descontando el espacio ocupado por el puntero dentro de cada bloque.
   * **Indexada (`allocateIndexed`):** asigna uno o más bloques índice (encadenados si el archivo supera la capacidad de un bloque índice) junto con los bloques de datos apuntados por estos.

3. **Eliminación y acceso lógico (`deleteFile` y `accessFile`)**
   * `deleteFile`: libera todos los bloques (datos e índices) pertenecientes al archivo seleccionado y actualiza el contador de bloques libres.
   * `accessFile`: traduce un desplazamiento lógico en bytes (`logical_offset_bytes`) al bloque físico correspondiente y calcula el costo real en accesos a disco según el mecanismo elegido.

4. **Eventos periódicos y término de simulación (`Simulator`)**
   * **Cada $2\text{ s}$:** genera un archivo de tamaño aleatorio dentro del rango configurado e intenta asignarlo en el disco.
   * **A partir de los $30\text{ s}$, cada $5\text{ s}$:** elimina un archivo activo aleatorio liberando sus bloques.
   * **A partir de los $30\text{ s}$, cada $5\text{ s}$:** selecciona un archivo y una posición lógica aleatoria, mostrando su bloque físico y la cantidad de accesos necesarios.
   * **Término y estadísticas:** si falla la creación de un archivo por falta de espacio o por fragmentación externa en modo contiguo, detiene todos los hilos y despliega utilización del disco, archivos creados y eliminados, fragmentación interna y externa, y promedio de accesos físicos por acceso lógico.

---

## Decisiones de diseño

* **Tamaño de puntero (`POINTER_SIZE_BYTES = 4`):** se asumió un direccionamiento de bloques de 32 bits (4 bytes por puntero), valor estándar en sistemas de archivos simulados.
* **Estrategia First-Fit en asignación contigua:** se eligió *First-Fit* por su simplicidad y eficiencia temporal $O(N)$ al recorrer el mapa de bloques, evidenciando de manera clara la aparición de huecos y fragmentación externa.
* **Descuento real de espacio en asignación enlazada:** cada bloque almacena `block_size_bytes - 4` bytes útiles de datos, reflejando el overhead real del puntero al siguiente bloque. El acceso al bloque lógico $k$ recorre la cadena desde `start_block` con un costo de $k + 1$ accesos.
* **Bloques índice encadenados en asignación indexada:** en cada bloque índice se reserva 1 puntero para enlazar a un bloque índice adicional en caso de archivos grandes o tamaños de bloque pequeños. Para archivos que caben en un único bloque índice, cualquier acceso cuesta exactamente `2` accesos (1 bloque índice + 1 bloque de datos); si requiere encadenamiento, se suma `1` acceso por cada salto de índice.
* **Métrica de fragmentación externa:** en modo enlazado e indexado es `0%` (no requieren contigüidad). En modo contiguo se calcula como:
  $$\text{Fragmentación externa} = \left(1 - \frac{\text{mayor hueco contiguo libre}}{\text{total de bloques libres}}\right) \times 100\%$$
* **Sincronización concurrente:** los eventos periódicos se protegen mediante un `std::mutex` sobre la instancia compartida de `Disk` para evitar condiciones de carrera entre creación, eliminación y lecturas simultáneas.

---

## Resultados experimentales (Comparativa)

*(Valores reales obtenidos ejecutando los 3 mecanismos bajo los mismos parámetro durante el video, Disco = 2MB, Bloque = 4KB, Archivos = 60 – 100KB )*

| Métrica | Contigua | Enlazada | Indexada |
| :--- | :---: | :---: | :---: |
| Duración total **(s)** | 56.01 | 62.01 | 62.01 |
| Archivos creados / eliminados | 28/2 | 31/7 | 31/7 |
| Uso final del disco (**%**) | 89.84 | 96.68 | 95.31 |
| Fragmentación interna (**KB**) | 36 | 51.07 | 123.19 |
| Fragmentación externa (**%**) | 61.54 | 0 | 0 |
| Promedio accesos físicos / lógico | 6/6=1 | 80/7=11.43 | 14/7=2 |
