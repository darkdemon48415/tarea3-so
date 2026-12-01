#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include <csignal>

// Maneja la interrupción por teclado (Ctrl + C) para detener la simulación
namespace {
    volatile std::sig_atomic_t detenerPorSenal = 0;

    void manejarSigint(int) {
        detenerPorSenal = 1;
    }
}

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
    std::vector<size_t> bloquesDatos;       // Solo bloques de datos en orden logico
    std::vector<size_t> bloquesAsignados;   // Incluye bloque(s) indice si aplica
    std::optional<size_t> bloqueIndice;     // Principal bloque indice en asignacion Indexada
    std::optional<size_t> bloqueInicial;    // Primer bloque en asignacion Contigua
    int tiempoCreacionSeg;
};

struct Metricas {
    size_t archivosCreados = 0;
    size_t archivosEliminados = 0;
    size_t accesosLogicosRealizados = 0;
    size_t totalBloquesRecorridos = 0;
    size_t fragmentacionExternaBloques = 0;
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

// Cuenta la cantidad total de bloques libres disponibles en el disco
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

// Calcula bloques de datos necesarios (en KB) y descuenta 4 bytes por puntero en asignacion Enlazada ('E')
size_t calcularBloquesDatos(char mecanismo, size_t tamArchivoKB, double tamBloqueKB) {
    constexpr size_t tamPunteroBytes = 4;
    double tamBloqueBytesExacto = tamBloqueKB * 1024.0;
    double tamArchivoBytes = static_cast<double>(tamArchivoKB) * 1024.0;

    if (mecanismo == 'E') {
        double espacioUtilBytes = tamBloqueBytesExacto - static_cast<double>(tamPunteroBytes);
        if (espacioUtilBytes <= 0.0) {
            double exacto = tamArchivoBytes / std::max(1.0, tamBloqueBytesExacto);
            return static_cast<size_t>(std::ceil(exacto));
        }
        double exacto = tamArchivoBytes / espacioUtilBytes;
        return static_cast<size_t>(std::ceil(exacto));
    }

    double exacto = tamArchivoBytes / std::max(1.0, tamBloqueBytesExacto);
    return static_cast<size_t>(std::ceil(exacto));
}

// Sobrecarga auxiliar para calcular bloques de datos sin mecanismo explicito
size_t calcularBloquesDatos(size_t tamArchivoKB, double tamBloqueKB) {
    double exacto = static_cast<double>(tamArchivoKB) / tamBloqueKB;
    return static_cast<size_t>(std::ceil(exacto));
}


// Calcula bloques de índice necesarios según los bloques de datos y punteros de 4 bytes
size_t calcularBloquesIndice(size_t bloquesDatos, double tamBloqueKB) {
    constexpr size_t tamPunteroBytes = 4;
    size_t tamBloqueBytes = static_cast<size_t>(std::max(1.0, tamBloqueKB * 1024.0));
    size_t punterosPorBloqueIndice = std::max<size_t>(1, tamBloqueBytes / tamPunteroBytes);
    return static_cast<size_t>(
        std::ceil(static_cast<double>(bloquesDatos) / static_cast<double>(punterosPorBloqueIndice))
    );
}

// Calcula el total de bloques requeridos para un archivo segun el mecanismo (incluye bloques indice en 'I')
size_t calcularBloquesRequeridos(char mecanismo, size_t tamArchivoKB, double tamBloqueKB) {
    size_t bloquesDatos = calcularBloquesDatos(mecanismo, tamArchivoKB, tamBloqueKB);
    if (mecanismo == 'I') {
        return bloquesDatos + calcularBloquesIndice(bloquesDatos, tamBloqueKB);
    }
    return bloquesDatos;
}



// Calcula bloques libres que quedan en fragmentos (huecos contiguos menores al requerimiento
// en asignacion contigua, o bloques dispersos no utilizables como bloque contiguo).
size_t calcularFragmentacionExterna(
    const ConfigSimulacion& cfg,
    const std::vector<bool>& bloquesLibres,
    size_t bloquesRequeridosParaArchivo
) {
    if (cfg.mecanismo != 'C') {
        // En asignacion enlazada e indexada no ocurre fragmentacion externa por huecos contiguos.
        return 0;
    }

    size_t totalLibres = contarBloquesLibres(bloquesLibres);
    if (totalLibres < bloquesRequeridosParaArchivo) {
        return 0;
    }

    size_t huecosNoUtilizables = 0;
    size_t rachaActual = 0;

    for (size_t i = 0; i < bloquesLibres.size(); ++i) {
        if (bloquesLibres[i]) {
            ++rachaActual;
        } else {
            if (rachaActual > 0 && rachaActual < bloquesRequeridosParaArchivo) {
                huecosNoUtilizables += rachaActual;
            }
            rachaActual = 0;
        }
    }
    if (rachaActual > 0 && rachaActual < bloquesRequeridosParaArchivo) {
        huecosNoUtilizables += rachaActual;
    }

    return huecosNoUtilizables;
}

// Asigna bloques de disco a un archivo según el mecanismo elegido (C, E o I)
bool asignarArchivo(
    const ConfigSimulacion& cfg,
    std::vector<bool>& bloquesLibres,
    std::vector<int>& duenoBloque, // -1 = libre, >= 0 = id de archivo
    ArchivoSimulado& archivo
) {
    archivo.bloquesDatos.clear();
    archivo.bloquesAsignados.clear();
    archivo.bloqueIndice.reset();
    archivo.bloqueInicial.reset();

    size_t bloquesDatos = calcularBloquesDatos(cfg.mecanismo, archivo.tamanoKB, cfg.tamBloqueKB);
    archivo.bloquesDatosNecesarios = bloquesDatos;

    if (cfg.mecanismo == 'C') {
        auto inicio = buscarBloquesContiguos(bloquesLibres, bloquesDatos);
        if (!inicio.has_value()) {
            return false;
        }
        archivo.bloqueInicial = *inicio;
        archivo.bloquesDatos.reserve(bloquesDatos);
        archivo.bloquesAsignados.reserve(bloquesDatos);
        for (size_t i = 0; i < bloquesDatos; ++i) {
            size_t idx = *inicio + i;
            bloquesLibres[idx] = false;
            duenoBloque[idx] = static_cast<int>(archivo.id);
            archivo.bloquesDatos.push_back(idx);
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
        archivo.bloquesDatos = elegidos;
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
        archivo.bloquesDatos.reserve(bloquesDatos);
        for (size_t i = bloquesIndiceNecesarios; i < elegidos.size(); ++i) {
            archivo.bloquesDatos.push_back(elegidos[i]);
        }
        archivo.bloquesAsignados = std::move(elegidos);
        return true;
    }

    return false;
}

// Elimina un archivo activo al azar y libera sus bloques en el disco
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

// Simula la lectura de un bloque lógico al azar y suma los accesos físicos necesarios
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

    if (archivo.bloquesDatos.empty()) return;

    std::uniform_int_distribution<size_t> distBloqueLogico(0, archivo.bloquesDatos.size() - 1);
    size_t bloqueLogico = distBloqueLogico(gen);

    size_t ubicacionFisica = archivo.bloquesDatos[bloqueLogico];
    size_t accesosNecesarios = 1;

    if (cfg.mecanismo == 'C') {
        ubicacionFisica = archivo.bloqueInicial.value_or(0) + bloqueLogico;
        accesosNecesarios = 1;
    } else if (cfg.mecanismo == 'E') {
        ubicacionFisica = archivo.bloquesDatos[bloqueLogico];
        accesosNecesarios = bloqueLogico + 1;
    } else if (cfg.mecanismo == 'I') {
        ubicacionFisica = archivo.bloquesDatos[bloqueLogico];
        size_t bloquesIndice = (archivo.bloquesAsignados.size() > archivo.bloquesDatos.size())
                                   ? (archivo.bloquesAsignados.size() - archivo.bloquesDatos.size())
                                   : 1;
        accesosNecesarios = bloquesIndice + 1;
    }

    ++metricas.accesosLogicosRealizados;
    metricas.totalBloquesRecorridos += accesosNecesarios;

    std::cout << "[t=" << tiempoSeg << "s] [ACCESO LOGICO] Archivo " << archivo.nombre
              << " | bloque logico #" << bloqueLogico
              << " -> bloque fisico #" << ubicacionFisica
              << " | accesos necesarios: " << accesosNecesarios << "\n";
}

// Imprime en consola el resumen de métricas y utilización al terminar la simulación
void mostrarEstadisticasFinales(
    const ConfigSimulacion& cfg,
    const std::vector<bool>& bloquesLibres,
    const std::vector<ArchivoSimulado>& archivosActivos,
    const Metricas& metricas,
    const std::string& motivoFin
) {
    size_t libres = contarBloquesLibres(bloquesLibres);
    size_t ocupados = cfg.totalBloques - libres;
    double utilizacionPct = (cfg.totalBloques > 0)
                                ? (static_cast<double>(ocupados) / static_cast<double>(cfg.totalBloques)) * 100.0
                                : 0.0;
    double promedioAccesos = (metricas.accesosLogicosRealizados > 0)
                                 ? (static_cast<double>(metricas.totalBloquesRecorridos) /
                                    static_cast<double>(metricas.accesosLogicosRealizados))
                                 : 0.0;
    double fragExternaKB = static_cast<double>(metricas.fragmentacionExternaBloques) * cfg.tamBloqueKB;

    std::cout << "\n======================================================\n";
    std::cout << "                     REPORTE FINAL\n";
    std::cout << "========================================================\n";
    std::cout << "Motivo de termino: " << motivoFin << "\n";
    std::cout << "Mecanismo utilizado: " << cfg.mecanismo << "\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Utilizacion del disco: " << ocupados << " / " << cfg.totalBloques
              << " bloques (" << utilizacionPct << "%)\n";
    std::cout << "Archivos creados: " << metricas.archivosCreados << "\n";
    std::cout << "Archivos eliminados: " << metricas.archivosEliminados << "\n";
    std::cout << "Archivos activos al finalizar: " << archivosActivos.size() << "\n";
    std::cout << "Fragmentacion externa registrada: " << metricas.fragmentacionExternaBloques
              << " bloques (" << fragExternaKB << " KB)\n";
    std::cout << "Promedio de accesos por consulta logica: " << promedioAccesos << "\n";
    std::cout << "======================================================\n";
}

// Ejecuta el ciclo principal de simulación paso a paso hasta llenar el disco o recibir Ctrl + C
int main() {
    std::signal(SIGINT, manejarSigint);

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

    constexpr int msPorSegundoSimulado = 1000;

    std::cout << "\n--- Simulacion iniciada (mecanismo " << cfg.mecanismo << ") ---\n";
    std::cout << "Total bloques: " << cfg.totalBloques
              << " | Presiona Ctrl + C para detener y ver el reporte final.\n\n";

    size_t siguienteId = 1;
    int tiempoSeg = 0;
    std::string motivoFin = "Simulacion detenida";

    while (!detenerPorSenal) {
        std::this_thread::sleep_for(std::chrono::milliseconds(msPorSegundoSimulado));
        if (detenerPorSenal) {
            break;
        }

        ++tiempoSeg;

        if (tiempoSeg % 2 == 0) {
            size_t tamAleatorioKB = distTam(gen);
            ArchivoSimulado nuevo{
                siguienteId,
                "archivo_" + std::to_string(siguienteId) + ".dat",
                tamAleatorioKB,
                0,
                {},
                {},
                std::nullopt,
                std::nullopt,
                tiempoSeg
            };

            size_t bloquesReq = calcularBloquesRequeridos(cfg.mecanismo, tamAleatorioKB, cfg.tamBloqueKB);

            if (asignarArchivo(cfg, bloquesLibres, duenoBloque, nuevo)) {
                ++metricas.archivosCreados;
                metricas.fragmentacionExternaBloques =
                    calcularFragmentacionExterna(cfg, bloquesLibres, bloquesReq);

                std::cout << "[t=" << tiempoSeg << "s] [CREACION] " << nuevo.nombre
                          << " (" << nuevo.tamanoKB << " KB, "
                          << nuevo.bloquesAsignados.size() << " bloques)"
                          << " | Frag. ext.: " << metricas.fragmentacionExternaBloques << " bloques\n";

                archivosActivos.push_back(std::move(nuevo));
                ++siguienteId;
            } else {
                size_t libresActuales = contarBloquesLibres(bloquesLibres);
                metricas.fragmentacionExternaBloques =
                    calcularFragmentacionExterna(cfg, bloquesLibres, bloquesReq);

                std::cout << "[t=" << tiempoSeg << "s] [SIN ESPACIO] No se pudo asignar "
                          << nuevo.nombre << " (" << nuevo.tamanoKB << " KB, "
                          << bloquesReq << " bloques requeridos).\n";

                if (cfg.mecanismo == 'C' && libresActuales >= bloquesReq) {
                    motivoFin = "Fragmentacion externa impide asignacion contigua para archivo de " +
                                std::to_string(tamAleatorioKB) + " KB";
                } else {
                    motivoFin = "Espacio insuficiente en el disco para asignar nuevo archivo";
                }
                break;
            }
        }

        if (!detenerPorSenal && tiempoSeg >= 30 && tiempoSeg % 5 == 0) {
            eliminarArchivoAleatorio(archivosActivos, bloquesLibres, duenoBloque, gen, metricas, tiempoSeg);
            simularAccesoLogico(cfg, archivosActivos, gen, metricas, tiempoSeg);

            size_t muestraReq = calcularBloquesRequeridos(cfg.mecanismo, cfg.minArchivoKB, cfg.tamBloqueKB);
            metricas.fragmentacionExternaBloques =
                calcularFragmentacionExterna(cfg, bloquesLibres, muestraReq);
        }
    }

    if (detenerPorSenal) {
        motivoFin = "Interrumpida manualmente por el usuario (Ctrl + C)";
    }

    mostrarEstadisticasFinales(cfg, bloquesLibres, archivosActivos, metricas, motivoFin);
    return 0;
}