# Simulación de Mecanismos de Asignación de Archivos (Tarea Nº 3 - Sistemas Operativos)

Simulador en **C++17** diseñado para ejecutarse en ambiente **UNIX** que modela la asignación de bloques en almacenamiento secundario mediante **Asignación Contigua (`C`)**, **Enlazada (`E`)** e **Indexada (`I`)**.

## Compilación y ejecución en UNIX

Compila con `g++` habilitando el estándar C++17, advertencias y soporte de hilos (`-lpthread`):
```
g++ -Wall -Wextra -std=c++17 -lpthread main.cpp -o simulador
```

## Ejecución

```
./simulador
```

Al iniciar, el programa solicita por entrada estándar:

1. Tamaño del disco (MB)
2. Tamaño de cada bloque (KB)
3. Mecanismo de asignación: C (Contigua), E (Enlazada) o I (Indexada)
4. Rango de tamaño de archivos (mínimo y máximo en KB)

Para detener la simulación en cualquier momento y mostrar el reporte final con las métricas acumuladas, presiona Ctrl + C.

# Funcionamiento de la simulación
## Estructuras de datos
```ConfigSimulacion```: almacena el tamaño del disco (MB), tamaño de bloque (KB), mecanismo (```C```, ```E``` o ```I```), rango de tamaños de archivo (KB) y cantidad total de bloques lógicos (```(tamDiscoMB * 1024) / tamBloqueKB```).

```ArchivoSimulado```: conserva el identificador, nombre, tamaño, ```bloquesDatos``` (exclusivamente bloques de datos en orden lógico, sin bloques de índice) y ```bloquesAsignados``` (todos los bloques reservados, incluyendo índice cuando aplica), además de ```bloqueInicial``` o ```bloqueIndice```.

```MetricasSimulacion``` y vectores de estado (```bloquesLibres```, ```duenoBloque```): rastrean disponibilidad por bloque, archivos creados/eliminados, accesos lógicos, bloques recorridos y fragmentación externa.

# Funciones principales:

```leerConfiguracion``` y ```leerMecanismo```: validan los parámetros iniciales y la selección de ```C```, ```E``` o ```I```.

```calcularBloquesDatos```, ```calcularBloquesIndice``` y ```calcularBloquesRequeridos```: determinan cuántos bloques requiere un archivo según su tamaño en bytes y el mecanismo elegido.

```asignarArchivo```, ```buscarBloquesContiguos``` y ```tomarBloquesLibres```: asignan bloques contiguos (primer ajuste) en ```C```, bloques dispersos en ```E```, o bloque(s) índice más bloques de datos en ```I```.

```eliminarArchivoAleatorio``` y ```simularAccesoLogico```: a partir de ```t = 30s``` (cada 5s), liberan un archivo activo al azar y consultan un bloque lógico de un archivo activo reportando su bloque físico y el costo de acceso.

```calcularFragmentacionExterna``` y ```mostrarEstadisticasFinales```: cuantifican huecos inutilizables en asignación contigua y emiten el reporte final.

**Punteros de 4 bytes** (```kTamPunteroBytes = 4```): se asumen punteros de 4 bytes tanto en la asignación Indexada (para calcular cuántos punteros caben por bloque índice) como en la asignación Enlazada, donde cada bloque útil de datos dispone de ```tamBloqueBytes - 4``` bytes para carga útil al calcular los bloques necesarios del archivo.

**Manejo de señales SIGINT**: se registra ```manejarSigint``` mediante ```std::signal(SIGINT, manejarSigint```) sobre una bandera ```volatile std::sig_atomic_t detenerPorSenal```, permitiendo interrumpir el bucle temporal con ```Ctrl + C``` y ejecutar ```mostrarEstadisticasFinales``` antes de salir.
