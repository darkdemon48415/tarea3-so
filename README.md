# Simulación de Mecanismos de Asignación de Archivos (Tarea Nº 3 - Sistemas Operativos)

Simulador en **C++17** diseñado para ejecutarse en ambiente **UNIX** que modela la asignación de bloques en almacenamiento secundario mediante **Asignación Contigua (`C`)**, **Enlazada (`E`)** e **Indexada (`I`)**.

## Requisitos y compilación en UNIX

Asegúrate de contar con un compilador compatible con C++17 (`g++`) en un entorno UNIX/Linux:

```bash
g++ -std=c++17 -Wall -Wextra main.cpp -o simulador
```

## Ejecución

```bash
./simulador
```

Al iniciar, el programa solicita por entrada estándar:

1. Tamaño del disco (MB)
2. Tamaño de cada bloque (KB)
3. Mecanismo de asignación: C (Contigua), E (Enlazada) o I (Indexada)
4. Rango de tamaño de archivos (mínimo y máximo en KB)

Para detener la simulación en cualquier momento y mostrar el reporte final con las métricas acumuladas, presiona Ctrl + C.

# Funcionamiento de la simulación
## Inicialización del disco
Divide lógicamente el disco en bloques según el tamaño en MB y el tamaño de bloque en KB, manteniendo el registro de bloques libres y ocupados.

## Creación periódica (cada 2 segundos)
Genera archivos simulados con tamaño aleatorio dentro del rango configurado y asigna los bloques correspondientes según el mecanismo seleccionado (considerando tramos contiguos en C, secuencia enlazada en E y bloque(s) índice en I).

## Eventos periódicos desde los 30 segundos (cada 5 segundos)

- Elimina un archivo activo al azar y libera sus bloques.
- Simula el acceso a un bloque lógico de un archivo aleatorio, mostrando su ubicación física y la cantidad de accesos necesarios.
- Registra la fragmentación externa cuando aplica.

## Condición de término y reporte final
Finaliza si no hay espacio suficiente para asignar un archivo, si la fragmentación externa impide la asignación contigua o al recibir Ctrl + C, desplegando utilización del disco, archivos creados/eliminados, fragmentación externa y promedio de accesos por consulta lógica.
