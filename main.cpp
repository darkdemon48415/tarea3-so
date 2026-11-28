#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <thread>

// Configuracion Simulacion: Crea los parametros requeridos
struct ConfigSimulacion {
    double tamDiscoMB;
    double tamBloqueKB;
    char mecanismo;       // 'C' (Contigua), 'E' (Enlazada), 'I' (Indexada)
    size_t minArchivoKB;
    size_t maxArchivoKB;
    size_t totalBloques;
};

struct ArchivoSimulado {
    size_t id;
    std::string nombre;
    size_t tamanoKB;
    size_t bloquesDatosNecesarios;
    std::vector<size_t> bloquesAsignados;   // Incluye bloque(s) indice si aplica
    std::optional<size_t> bloqueIndice;     // Principal bloque indice en asignacion Indexada
    std::optional<size_t> bloqueInicial;    // Primer bloque en asignacion Contigua
    int tiempoCreacionSeg;
};

struct Metricas {
    size_t archivosEliminados = 0;
    size_t accesosLogicosRealizados = 0;
    size_t totalBloquesRecorridos = 0;
};

// Leer el Mecanismo: El usuario elige 1 de los 3 mencanismos de la asignación
char leerMecanismo() {
    while (true) {
        std::string entrada;
        std::cout << "Mecanismo de asignacion - Contigua (C), Enlazada (E), Indexada (I): ";
        std::cin >> entrada;

        if (entrada.size() == 1) {
            char c = static_cast<char>(std::toupper(static_cast<unsigned char>(entrada[0])));
            if (c == 'C' || c == 'E' || c == 'I') {
                return c;
            }
        }
        std::cout << "Entrada invalida. Ingresa solo C, E o I.\n";
    }
}

// Leer la Configuracion: El usuario ingresa el tamano del disco y de cada bloque. Al igual que el rango max y min
bool leerConfiguracion(ConfigSimulacion& cfg) {
    std::cout << "Tamano del disco (MB): ";
    if (!(std::cin >> cfg.tamDiscoMB) || cfg.tamDiscoMB <= 0) return false;

    std::cout << "Tamano de cada bloque (KB): ";
    if (!(std::cin >> cfg.tamBloqueKB) || cfg.tamBloqueKB <= 0) return false;

    cfg.mecanismo = leerMecanismo();

    std::cout << "Rango de tamano de archivos - minimo (KB): ";
    if (!(std::cin >> cfg.minArchivoKB) || cfg.minArchivoKB == 0) return false;

    std::cout << "Rango de tamano de archivos - maximo (KB): ";
    if (!(std::cin >> cfg.maxArchivoKB) || cfg.maxArchivoKB < cfg.minArchivoKB) return false;

    // Realiza una Conversión de MegaBytes a KiloBytes
    // 1 MB = 1024 KB -> total de bloques logicos
    double totalKB = cfg.tamDiscoMB * 1024;
    // Guarda el total de bloques
    cfg.totalBloques = static_cast<size_t>(totalKB / cfg.tamBloqueKB);

    // Se asegura de que el disco tenga suficiente
    // espacio para que al menos un bloque completo
    return cfg.totalBloques > 0;
}

size_t contarBloquesLibres(const std::vector<bool>& bloquesLibres) {
    return static_cast<size_t>(std::count(bloquesLibres.begin(), bloquesLibres.end(), true));
}

// Busca un tramo contiguo de `cantidad` bloques libres; devuelve indice inicial si existe
std::optional<size_t> buscarBloquesContiguos(const std::vector<bool>& bloquesLibres, size_t cantidad) {
    if (cantidad == 0 || cantidad > bloquesLibres.size()) return std::nullopt;

    size_t racha = 0;
    for (size_t i = 0; i < bloquesLibres.size(); ++i) {
        if (bloquesLibres[i]) {
            ++racha;
            if (racha == cantidad) {
                return i + 1 - cantidad;
            }
        } else {
            racha = 0;
        }
    }
    return std::nullopt;
}

// Toma `cantidad` bloques libres dispersos; devuelve vacio si no hay suficientes
std::vector<size_t> tomarBloquesLibres(const std::vector<bool>& bloquesLibres, size_t cantidad) {
    std::vector<size_t> elegidos;
    elegidos.reserve(cantidad);

    for (size_t i = 0; i < bloquesLibres.size() && elegidos.size() < cantidad; ++i) {
        if (bloquesLibres[i]) {
            elegidos.push_back(i);
        }
    }

    if (elegidos.size() < cantidad) {
        return {};
    }
    return elegidos;
}

// Calcula bloques de datos necesarios (en KB)
size_t calcularBloquesDatos(size_t tamArchivoKB, double tamBloqueKB) {
    double exacto = static_cast<double>(tamArchivoKB) / tamBloqueKB;
    return static_cast<size_t>(std::ceil(exacto));
}

bool asignarArchivo(
    const ConfigSimulacion& cfg,
    std::vector<bool>& bloquesLibres,
    std::vector<int>& duenoBloque, // -1 = libre, >= 0 = id de archivo
    ArchivoSimulado& archivo
) {
    size_t bloquesDatos = calcularBloquesDatos(archivo.tamanoKB, cfg.tamBloqueKB);
    archivo.bloquesDatosNecesarios = bloquesDatos;

    if (cfg.mecanismo == 'C') {
        auto inicio = buscarBloquesContiguos(bloquesLibres, bloquesDatos);
        if (!inicio.has_value()) {
            return false;
        }
        archivo.bloqueInicial = *inicio;
        for (size_t i = 0; i < bloquesDatos; ++i) {
            size_t idx = *inicio + i;
            bloquesLibres[idx] = false;
            duenoBloque[idx] = static_cast<int>(archivo.id);
            archivo.bloquesAsignados.push_back(idx);
        }
        return true;
    }

    if (cfg.mecanismo == 'E') {
        auto elegidos = tomarBloquesLibres(bloquesLibres, bloquesDatos);
        if (elegidos.empty()) {
            return false;
        }
        for (size_t idx : elegidos) {
            bloquesLibres[idx] = false;
            duenoBloque[idx] = static_cast<int>(archivo.id);
        }
        archivo.bloquesAsignados = std::move(elegidos);
        return true;
    }

    if (cfg.mecanismo == 'I') {
        // Asumimos punteros de 4 bytes y tamBloqueKB en KB (1 KB = 1024 bytes)
        constexpr size_t tamPunteroBytes = 4;
        size_t tamBloqueBytes = static_cast<size_t>(std::max(1.0, cfg.tamBloqueKB * 1024.0));
        size_t punterosPorBloqueIndice = std::max<size_t>(1, tamBloqueBytes / tamPunteroBytes);
        size_t bloquesIndiceNecesarios = static_cast<size_t>(
            std::ceil(static_cast<double>(bloquesDatos) / static_cast<double>(punterosPorBloqueIndice))
        );

        size_t totalNecesarios = bloquesDatos + bloquesIndiceNecesarios;
        auto elegidos = tomarBloquesLibres(bloquesLibres, totalNecesarios);
        if (elegidos.empty()) {
            return false;
        }

        archivo.bloqueIndice = elegidos.front();
        for (size_t idx : elegidos) {
            bloquesLibres[idx] = false;
            duenoBloque[idx] = static_cast<int>(archivo.id);
        }
        archivo.bloquesAsignados = std::move(elegidos);
        return true;
    }

    return false;
}


void eliminarArchivoAleatorio(
    std::vector<ArchivoSimulado>& archivosActivos,
    std::vector<bool>& bloquesLibres,
    std::vector<int>& duenoBloque,
    std::mt19937& gen,
    Metricas& metricas,
    int tiempoSeg
) {
    if (archivosActivos.empty()) return;

    std::uniform_int_distribution<size_t> distIdx(0, archivosActivos.size() - 1);
    size_t pos = distIdx(gen);
    ArchivoSimulado objetivo = archivosActivos[pos];

    for (size_t bloque : objetivo.bloquesAsignados) {
        if (bloque < bloquesLibres.size()) {
            bloquesLibres[bloque] = true;
            duenoBloque[bloque] = -1;
        }
    }

    archivosActivos.erase(archivosActivos.begin() + static_cast<std::ptrdiff_t>(pos));
    ++metricas.archivosEliminados;

    std::cout << "[t=" << tiempoSeg << "s] [ELIMINACION] Se elimino " << objetivo.nombre
              << " (" << objetivo.bloquesAsignados.size() << " bloques liberados)\n";
}



void simularAccesoLogico(
    const ConfigSimulacion& cfg,
    const std::vector<ArchivoSimulado>& archivosActivos,
    std::mt19937& gen,
    Metricas& metricas,
    int tiempoSeg
) {
    if (archivosActivos.empty()) return;

    std::uniform_int_distribution<size_t> distArchivo(0, archivosActivos.size() - 1);
    const ArchivoSimulado& archivo = archivosActivos[distArchivo(gen)];

    size_t totalBloquesDatos = std::max<size_t>(1, archivo.bloquesDatosNecesarios);
    std::uniform_int_distribution<size_t> distBloqueLogico(0, totalBloquesDatos - 1);
    size_t bloqueLogico = distBloqueLogico(gen);

    size_t bloquesRecorridos = 1;
    if (cfg.mecanismo == 'C') {
        // Acceso directo al bloque calculado
        bloquesRecorridos = 1;
    } else if (cfg.mecanismo == 'E') {
        // Recorre secuencialmente desde el inicio hasta el bloque logico solicitado
        bloquesRecorridos = bloqueLogico + 1;
    } else if (cfg.mecanismo == 'I') {
        // Lee bloque(s) de indice + bloque de datos
        size_t bloquesIndice = (archivo.bloquesAsignados.size() > archivo.bloquesDatosNecesarios)
                                   ? (archivo.bloquesAsignados.size() - archivo.bloquesDatosNecesarios)
                                   : 1;
        bloquesRecorridos = bloquesIndice + 1;
    }

    ++metricas.accesosLogicosRealizados;
    metricas.totalBloquesRecorridos += bloquesRecorridos;

    std::cout << "[t=" << tiempoSeg << "s] [ACCESO LOGICO] Archivo " << archivo.nombre
              << " | bloque logico #" << bloqueLogico
              << " | bloques inspeccionados: " << bloquesRecorridos << "\n";
}


void imprimirResumenArchivo(const ArchivoSimulado& a, char mecanismo) {
    std::cout << "[t=" << a.tiempoCreacionSeg << "s] Creado " << a.nombre
              << " (" << a.tamanoKB << " KB) -> bloques asignados: "
              << a.bloquesAsignados.size();

    if (mecanismo == 'C' && a.bloqueInicial.has_value()) {
        std::cout << " [contiguo desde #" << *a.bloqueInicial << "]";
    } else if (mecanismo == 'E' && !a.bloquesAsignados.empty()) {
        std::cout << " [enlazada: #" << a.bloquesAsignados.front();
        for (size_t i = 1; i < a.bloquesAsignados.size(); ++i) {
            std::cout << " -> #" << a.bloquesAsignados[i];
        }
        std::cout << "]";
    } else if (mecanismo == 'I' && a.bloqueIndice.has_value()) {
        std::cout << " [indice en #" << *a.bloqueIndice << "]";
    }
    std::cout << "\n";
}



int main() {
    ConfigSimulacion cfg{};
    if (!leerConfiguracion(cfg)) {
        std::cerr << "Error en los parametros ingresados.\n";
        return 1;
    }

    std::vector<bool> bloquesLibres(cfg.totalBloques, true);
    std::vector<int> duenoBloque(cfg.totalBloques, -1);
    std::vector<ArchivoSimulado> archivosActivos;
    Metricas metricas;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<size_t> distTam(cfg.minArchivoKB, cfg.maxArchivoKB);

    // 1000 ms = 1 segundo real por cada segundo simulado.
    // Puedes bajarlo a 150-200 ms durante tus pruebas para llegar rapido a t = 30s+.
    constexpr int msPorSegundoSimulado = 200;
    constexpr int duracionTotalSeg = 45; // Demo hasta 45s para ver creacion + eventos desde t=30s

    std::cout << "\n--- Simulacion iniciada (mecanismo " << cfg.mecanismo << ") ---\n";
    std::cout << "Total bloques: " << cfg.totalBloques << "\n\n";

    size_t siguienteId = 1;
    bool falloAsignacion = false;

    for (int t = 1; t <= duracionTotalSeg; ++t) {
        std::this_thread::sleep_for(std::chrono::milliseconds(msPorSegundoSimulado));

        // Cada 2 segundos: crear un archivo con tamano aleatorio en el rango
        if (t % 2 == 0) {
            size_t tamAleatorioKB = distTam(gen);
            ArchivoSimulado nuevo{
                siguienteId,
                "archivo_" + std::to_string(siguienteId) + ".dat",
                tamAleatorioKB,
                0,
                {},
                std::nullopt,
                std::nullopt,
                t
            };

            if (asignarArchivo(cfg, bloquesLibres, duenoBloque, nuevo)) {
                std::cout << "[t=" << t << "s] [CREACION] " << nuevo.nombre
                          << " (" << nuevo.tamanoKB << " KB, "
                          << nuevo.bloquesAsignados.size() << " bloques)\n";
                archivosActivos.push_back(std::move(nuevo));
                ++siguienteId;
            } else {
                std::cout << "[t=" << t << "s] [SIN ESPACIO] No se pudo asignar "
                          << nuevo.nombre << " (" << nuevo.tamanoKB << " KB).\n";
                falloAsignacion = true;
            }
        }

        // A partir de los 30 segundos, cada 5 segundos: eliminar archivo al azar y simular acceso logico
        if (t >= 30 && t % 5 == 0) {
            eliminarArchivoAleatorio(archivosActivos, bloquesLibres, duenoBloque, gen, metricas, t);
            simularAccesoLogico(cfg, archivosActivos, gen, metricas, t);
        }

        if (falloAsignacion && archivosActivos.empty()) {
            break;
        }
    }

    std::cout << "\n--- Resumen etapa 3 ---\n";
    std::cout << "Archivos activos restantes: " << archivosActivos.size() << "\n";
    std::cout << "Bloques libres: " << contarBloquesLibres(bloquesLibres)
              << " / " << cfg.totalBloques << "\n";
    std::cout << "Archivos eliminados (desde t=30s): " << metricas.archivosEliminados << "\n";
    std::cout << "Accesos logicos simulados (desde t=30s): " << metricas.accesosLogicosRealizados << "\n";
    std::cout << "Total bloques recorridos en accesos: " << metricas.totalBloquesRecorridos << "\n";

    return 0;
}