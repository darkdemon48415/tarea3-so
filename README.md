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
```ConfigSimulacion```: Almacena el tamaño del disco (MB), tamaño de bloque (KB), mecanismo (```C```, ```E``` o ```I```), rango de tamaños de archivo (KB) y cantidad total de bloques lógicos (```(tamDiscoMB * 1024) / tamBloqueKB```).

```ArchivoSimulado```: Conserva el identificador, nombre, tamaño, ```bloquesDatos``` (exclusivamente bloques de datos en orden lógico, sin bloques de índice) y ```bloquesAsignados``` (todos los bloques reservados, incluyendo índice cuando aplica), además de ```bloqueInicial``` o ```bloqueIndice```.

```Metricas``` y vectores de estado (```bloquesLibres```, ```duenoBloque```): Rastrean disponibilidad por bloque, archivos creados/eliminados, accesos lógicos, bloques recorridos y fragmentación externa.

# Funciones principales:

```leerConfiguracion``` y ```leerMecanismo```: Validan los parámetros iniciales y la selección de ```C```, ```E``` o ```I```.

```calcularBloquesDatos```, ```calcularBloquesIndice``` y ```calcularBloquesRequeridos```: Determinan cuántos bloques requiere un archivo según su tamaño en bytes y el mecanismo elegido.

```asignarArchivo```, ```buscarBloquesContiguos``` y ```tomarBloquesLibres```: Asignan bloques contiguos (primer ajuste) en ```C```, bloques dispersos en ```E```, o bloque(s) índice más bloques de datos en ```I```.

```eliminarArchivoAleatorio``` y ```simularAccesoLogico```: A partir de ```t = 30s``` (cada 5s), liberan un archivo activo al azar y consultan un bloque lógico de un archivo activo reportando su bloque físico y el costo de acceso.

```calcularFragmentacionExterna``` y ```mostrarEstadisticasFinales```: Cuantifican huecos inutilizables en asignación contigua y emiten el reporte final.

# Decisiones de diseño
- **Representación del disco**: Se emplean los vectores en memoria ```bloquesLibres``` (```std::vector<bool>```) y ```duenoBloque``` (```std::vector<int>```) indexados por número de bloque lógico (```0``` a ```totalBloques - 1```). Esto permite consultar o actualizar el estado libre/ocupado y la pertenencia de un bloque en tiempo O(1) durante asignaciones, liberaciones y verificaciones.
- **Tamaño de punteros**: Se adopta ```tamPunteroBytes = 4``` bytes para modelar las direcciones de bloque. En la asignación Enlazada (```E```), cada bloque útil de datos dispone de ```tamBloqueBytes - 4``` bytes de carga útil al calcular cuántos bloques requiere un archivo; en la asignación **Indexada** (```I```), determina cuántos punteros caben en un bloque índice (```tamBloqueBytes / 4```) para calcular la cantidad de bloques índice necesarios.
- **Estrategia de asignación contigua**: ```buscarBloquesContiguos``` implementa First-Fit (primer ajuste), recorriendo secuencialmente el arreglo ```bloquesLibres``` y seleccionando el primer tramo contiguo de bloques libres que satisfaga la cantidad solicitada, evitando búsquedas adicionales sobre todo el disco una vez encontrado un hueco válido.

- **Cálculo de fragmentación externa y accesos**:
- **Fragmentación externa**: En asignación contigua (```C```), cuando el total de bloques libres es suficiente (```totalLibres >= bloquesRequeridosParaArchivo```) pero no existe un tramo contiguo capaz de albergar el archivo, ```calcularFragmentacionExterna``` suma los bloques libres pertenecientes a huecos contiguos de longitud menor a ```bloquesRequeridosParaArchivo```. En ```E``` e ```I``` el valor es ```0``` al no requerir contigüidad física.
- **Contabilización de accesos a disco**: En ```simularAccesoLogico```, para consultar el bloque lógico en la posición ```bloqueLogico``` (0-indexada) se contabilizan:
  - **Contigua (```C```)**: 1 acceso directo calculando ```bloqueInicial + bloqueLogico```.
  - **Enlazada (```E```)**: N + 1 accesos (donde N = ```bloqueLogico```), recorriendo secuencialmente los punteros desde el inicio del archivo hasta alcanzar el bloque solicitado (```bloqueLogico + 1```).
  - **Indexada (```I```)**: la lectura de los bloques índice asociados más 1 acceso al bloque de datos correspondiente (```bloquesIndice + 1```).
-  **Manejo de señales SIGINT**: Se registra ```manejarSigint``` mediante ```std::signal(SIGINT, manejarSigint)``` modificando una bandera volatile ```std::sig_atomic_t detenerPorSenal```. Esto permite interrumpir el bucle de simulación con ```Ctrl + C``` de forma segura ante señales y ejecutar ```mostrarEstadisticasFinales``` antes de finalizar el programa.
