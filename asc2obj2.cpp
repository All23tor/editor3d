#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

struct Vertex {
    double x{};
    double y{};
    double z{};
};

struct Normal {
    double x{};
    double y{};
    double z{};
};

struct Face {
    std::size_t a{};
    std::size_t b{};
    std::size_t c{};
};

// Un punto de la nube con la normal reportada por el escáner. La normal solo
// se usa para orientar la superficie; las normales finales del OBJ se
// recalculan de la geometría.
struct Point {
    Vertex v;
    Normal n;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<Face> faces;
    std::vector<Normal> normals;  // por vértice (suaves), calculadas al final
};

struct GridData {
    std::size_t columns{};
    std::size_t rows{};
    double xOrigin{};
    double yOrigin{};
    double cellSize{1.0};
    double noData{-9999.0};
    bool xIsCenter{false};
    bool yIsCenter{false};
    std::vector<double> heights;
};

static std::string toLower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

static std::string trim(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

static bool hasAscExtension(const fs::path& path) {
    return toLower(path.extension().string()) == ".asc";
}

static bool approximatelyEqual(double a, double b) {
    const double scale = std::max({1.0, std::abs(a), std::abs(b)});
    return std::abs(a - b) <= std::numeric_limits<double>::epsilon() * scale * 16.0;
}

static bool parseGrid(const fs::path& path, GridData& grid) {
    std::ifstream input(path);
    if (!input) return false;

    std::unordered_map<std::string, double> header;
    std::string line;
    std::streampos dataPosition{};

    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty()) continue;

        std::istringstream parser(line);
        std::string key;
        double value{};
        if (!(parser >> key >> value)) return false;

        key = toLower(key);
        const bool known = key == "ncols" || key == "nrows" ||
                           key == "xllcorner" || key == "yllcorner" ||
                           key == "xllcenter" || key == "yllcenter" ||
                           key == "cellsize" || key == "nodata_value";
        if (!known) return false;

        header[key] = value;
        dataPosition = input.tellg();

        const bool complete = header.count("ncols") && header.count("nrows") &&
                              header.count("cellsize") &&
                              (header.count("xllcorner") || header.count("xllcenter")) &&
                              (header.count("yllcorner") || header.count("yllcenter"));
        if (complete) break;
    }

    if (!header.count("ncols") || !header.count("nrows") ||
        !header.count("cellsize") ||
        (!header.count("xllcorner") && !header.count("xllcenter")) ||
        (!header.count("yllcorner") && !header.count("yllcenter"))) {
        return false;
    }

    grid.columns = static_cast<std::size_t>(header["ncols"]);
    grid.rows = static_cast<std::size_t>(header["nrows"]);
    grid.cellSize = header["cellsize"];
    grid.noData = header.count("nodata_value") ? header["nodata_value"] : -9999.0;
    grid.xIsCenter = header.count("xllcenter") != 0;
    grid.yIsCenter = header.count("yllcenter") != 0;
    grid.xOrigin = grid.xIsCenter ? header["xllcenter"] : header["xllcorner"];
    grid.yOrigin = grid.yIsCenter ? header["yllcenter"] : header["yllcorner"];

    if (grid.columns == 0 || grid.rows == 0 || grid.cellSize <= 0.0) return false;

    input.clear();
    input.seekg(dataPosition);
    grid.heights.clear();
    grid.heights.reserve(grid.columns * grid.rows);

    double value{};
    while (input >> value) grid.heights.push_back(value);
    return grid.heights.size() == grid.columns * grid.rows;
}

// Nube de puntos: una línea por punto con "x y z [nx ny nz]". La normal, si
// viene, se normaliza; si no, se rellena con (0,0,1) como marcador.
static bool parsePointCloud(const fs::path& path, std::vector<Point>& points) {
    std::ifstream input(path);
    if (!input) return false;

    points.clear();
    std::string line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        std::replace(line.begin(), line.end(), ',', ' ');
        std::replace(line.begin(), line.end(), ';', ' ');

        std::istringstream parser(line);
        Point point;
        if (!(parser >> point.v.x >> point.v.y >> point.v.z)) continue;

        parser >> point.n.x >> point.n.y >> point.n.z;
        const double length = std::sqrt(point.n.x * point.n.x +
                                        point.n.y * point.n.y +
                                        point.n.z * point.n.z);
        if (length > 0.0) {
            point.n.x /= length;
            point.n.y /= length;
            point.n.z /= length;
        } else {
            point.n = {0.0, 0.0, 1.0};
        }
        points.push_back(point);
    }
    return !points.empty();
}

static void appendGrid(const GridData& grid, Mesh& mesh) {
    std::vector<std::size_t> indices(grid.columns * grid.rows, 0);
    const double xCorrection = grid.xIsCenter ? 0.0 : grid.cellSize * 0.5;
    const double yCorrection = grid.yIsCenter ? 0.0 : grid.cellSize * 0.5;

    for (std::size_t row = 0; row < grid.rows; ++row) {
        for (std::size_t column = 0; column < grid.columns; ++column) {
            const std::size_t sourceIndex = row * grid.columns + column;
            const double height = grid.heights[sourceIndex];
            if (!std::isfinite(height) || approximatelyEqual(height, grid.noData)) continue;

            const double x = grid.xOrigin + xCorrection + column * grid.cellSize;
            const double y = grid.yOrigin + yCorrection +
                             static_cast<double>(grid.rows - 1 - row) * grid.cellSize;

            mesh.vertices.push_back({x, y, height});
            indices[sourceIndex] = mesh.vertices.size();  // Índices OBJ comienzan en 1.
        }
    }

    for (std::size_t row = 0; row + 1 < grid.rows; ++row) {
        for (std::size_t column = 0; column + 1 < grid.columns; ++column) {
            const std::size_t tl = indices[row * grid.columns + column];
            const std::size_t tr = indices[row * grid.columns + column + 1];
            const std::size_t bl = indices[(row + 1) * grid.columns + column];
            const std::size_t br = indices[(row + 1) * grid.columns + column + 1];

            if (tl && bl && tr) mesh.faces.push_back({tl, bl, tr});
            if (tr && bl && br) mesh.faces.push_back({tr, bl, br});
        }
    }
}

// Distancia típica entre puntos vecinos (percentil 90 sobre una muestra).
// Se usa como tamaño de celda de la rejilla de reconstrucción. El vecino más
// cercano de cada punto muestreado se busca contra TODA la nube (buscar solo
// entre muestras inflaría la distancia al separarlas ~N/maxSample).
static double estimateCellSize(const std::vector<Point>& points) {
    constexpr std::size_t maxSample = 512;
    const std::size_t step = std::max<std::size_t>(1, points.size() / maxSample);

    std::vector<double> nearest;
    nearest.reserve(maxSample);
    for (std::size_t i = 0; i < points.size(); i += step) {
        double best = std::numeric_limits<double>::max();
        for (std::size_t j = 0; j < points.size(); ++j) {
            if (i == j) continue;
            const double dx = points[i].v.x - points[j].v.x;
            const double dy = points[i].v.y - points[j].v.y;
            const double dz = points[i].v.z - points[j].v.z;
            const double d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < best)
                best = d2;
        }
        nearest.push_back(std::sqrt(best));
    }

    std::sort(nearest.begin(), nearest.end());
    const double cell = nearest[static_cast<std::size_t>(nearest.size() * 0.9)];
    return std::max(cell, 1e-4);
}

// Reconstruye una superficie desde la nube de puntos. Los escaneos se capturan
// como un campo de alturas z = f(x, y) (una sola superficie por celda), así que
// se rejilla por (x, y) y se triangula cada bloque 2x2 de celdas ocupadas. Las
// celdas vacías dejan huecos. El tamaño de celda se deduce del espaciado.
static void meshPointCloud(const std::vector<Point>& points, double cell, Mesh& mesh) {
    if (points.empty()) return;

    // Clave de celda: (gx, gy). floor() mantiene correctos los negativos.
    auto cellKey = [cell](const Point& p) {
        const std::int64_t gx = static_cast<std::int64_t>(std::floor(p.v.x / cell));
        const std::int64_t gy = static_cast<std::int64_t>(std::floor(p.v.y / cell));
        return (static_cast<std::uint64_t>(static_cast<std::int64_t>(gx)) << 32) ^
               static_cast<std::uint64_t>(static_cast<std::int64_t>(gy));
    };

    struct Accumulator {
        double x{}, y{}, z{};
        std::size_t count{};
    };

    std::unordered_map<std::uint64_t, Accumulator> cells;
    cells.reserve(points.size());
    for (const Point& p : points) {
        Accumulator& acc = cells[cellKey(p)];
        acc.x += p.v.x;
        acc.y += p.v.y;
        acc.z += p.v.z;
        ++acc.count;
    }

    // Un vértice por celda ocupada (el promedio quita el ruido del láser).
    std::unordered_map<std::uint64_t, std::size_t> index;
    index.reserve(cells.size());
    for (const auto& [key, acc] : cells) {
        mesh.vertices.push_back({acc.x / acc.count, acc.y / acc.count, acc.z / acc.count});
        index[key] = mesh.vertices.size();  // 1-based
    }

    // Triángulos de los bloques 2x2. El orden de los vértices es uniforme para
    // todo el mallado; la orientación final se ajusta después con las normales.
    for (const auto& [key, acc] : cells) {
        const std::uint64_t gx = key >> 32;
        const std::uint64_t gy = key & 0xFFFFFFFFu;

        const auto it10 = index.find(((gx + 1) << 32) | gy);
        const auto it11 = index.find(((gx + 1) << 32) | (gy + 1));
        const auto it01 = index.find((gx << 32) | (gy + 1));
        if (it10 == index.end() || it11 == index.end() || it01 == index.end()) continue;

        const std::size_t a = index.at(key);
        const std::size_t b = it10->second;
        const std::size_t c = it11->second;
        const std::size_t d = it01->second;
        mesh.faces.push_back({a, b, c});
        mesh.faces.push_back({a, c, d});
    }
}

static Normal crossNormal(const Vertex& a, const Vertex& b, const Vertex& c) {
    const Vertex u{b.x - a.x, b.y - a.y, b.z - a.z};
    const Vertex v{c.x - a.x, c.y - a.y, c.z - a.z};
    return {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
}

static double norm(const Normal& n) {
    return std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
}

// Normales suaves por vértice (promedio ponderado por área de las caras
// incidentes) y orientación global: si el promedio apunta en contra de
// "desired", se invierten las normales y el orden de los vértices de las caras.
static void finalizeMesh(Mesh& mesh, const Normal& desired) {
    if (mesh.vertices.empty() || mesh.faces.empty()) return;

    std::vector<Normal> accumulated(mesh.vertices.size(), {0.0, 0.0, 0.0});
    for (const Face& f : mesh.faces) {
        const Normal n = crossNormal(mesh.vertices[f.a - 1],
                                     mesh.vertices[f.b - 1],
                                     mesh.vertices[f.c - 1]);
        accumulated[f.a - 1].x += n.x;
        accumulated[f.a - 1].y += n.y;
        accumulated[f.a - 1].z += n.z;
        accumulated[f.b - 1].x += n.x;
        accumulated[f.b - 1].y += n.y;
        accumulated[f.b - 1].z += n.z;
        accumulated[f.c - 1].x += n.x;
        accumulated[f.c - 1].y += n.y;
        accumulated[f.c - 1].z += n.z;
    }

    Normal total{0.0, 0.0, 0.0};
    mesh.normals.resize(mesh.vertices.size());
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const double length = norm(accumulated[i]);
        if (length > 1e-12) {
            mesh.normals[i] = {accumulated[i].x / length,
                               accumulated[i].y / length,
                               accumulated[i].z / length};
        } else {
            mesh.normals[i] = {0.0, 0.0, 1.0};
        }
        total.x += mesh.normals[i].x;
        total.y += mesh.normals[i].y;
        total.z += mesh.normals[i].z;
    }

    if (total.x * desired.x + total.y * desired.y + total.z * desired.z < 0.0) {
        for (Normal& n : mesh.normals) {
            n.x = -n.x;
            n.y = -n.y;
            n.z = -n.z;
        }
        for (Face& f : mesh.faces)
            std::swap(f.b, f.c);
    }
}

// Centra el conjunto, lo escala para que su dimensión mayor mida targetSize y
// conserva las coordenadas reales (sin redondear: el redondeo destruía la
// geometría de las nubes de puntos).
static void centerScale(Mesh& mesh, double targetSize) {
    if (mesh.vertices.empty()) return;

    Vertex minimum = mesh.vertices.front();
    Vertex maximum = mesh.vertices.front();

    for (const Vertex& v : mesh.vertices) {
        minimum.x = std::min(minimum.x, v.x);
        minimum.y = std::min(minimum.y, v.y);
        minimum.z = std::min(minimum.z, v.z);
        maximum.x = std::max(maximum.x, v.x);
        maximum.y = std::max(maximum.y, v.y);
        maximum.z = std::max(maximum.z, v.z);
    }

    const Vertex center{
        (minimum.x + maximum.x) * 0.5,
        (minimum.y + maximum.y) * 0.5,
        (minimum.z + maximum.z) * 0.5
    };

    const double width = maximum.x - minimum.x;
    const double depth = maximum.y - minimum.y;
    const double height = maximum.z - minimum.z;
    const double largestDimension = std::max({width, depth, height});
    const double scale = largestDimension > 0.0 ? targetSize / largestDimension : 1.0;

    for (Vertex& v : mesh.vertices) {
        v.x = (v.x - center.x) * scale;
        v.y = (v.y - center.y) * scale;
        v.z = (v.z - center.z) * scale;
    }
}

static bool writeObj(const fs::path& outputPath, const Mesh& mesh) {
    std::ofstream output(outputPath);
    if (!output) return false;

    output << "# Convertido con asc2obj2 - v/vn/f (normales suaves por vertice)\n";

    output << std::fixed << std::setprecision(6);
    for (const Vertex& v : mesh.vertices) {
        output << "v " << v.x << ' ' << v.y << ' ' << v.z << '\n';
    }

    for (const Normal& n : mesh.normals) {
        output << "vn " << n.x << ' ' << n.y << ' ' << n.z << '\n';
    }

    for (const Face& f : mesh.faces) {
        output << "f " << f.a << "//" << f.a << ' '
               << f.b << "//" << f.b << ' '
               << f.c << "//" << f.c << '\n';
    }

    return true;
}

static void printUsage(const char* executable) {
    std::cerr
        << "Uso:\n  " << executable
        << " <archivo.asc | carpeta> <salida.obj> [tamano] [--recursive]\n\n"
        << "tamano: dimensión máxima final del modelo; por defecto 20.\n"
        << "--recursive: busca .asc en las subcarpetas (solo con carpeta).\n\n"
        << "Formatos .asc:\n"
        << "  * Rejilla ESRI (ncols/nrows/xllcorner/cellsize/... y valores).\n"
        << "  * Nube de puntos: \"x y z [nx ny nz]\" por línea. Se rejilla en\n"
        << "    (x, y) y se triangula; la normal del escáner solo orienta la\n"
        << "    superficie.\n\n"
        << "Ejemplo:\n  " << executable << " ./objetos scan.obj 20\n";
}

static void collectAscFiles(const fs::path& input, bool recursive, std::vector<fs::path>& files) {
    if (fs::is_regular_file(input)) {
        if (hasAscExtension(input)) files.push_back(input);
        return;
    }
    if (recursive) {
        for (const auto& entry : fs::recursive_directory_iterator(input)) {
            if (entry.is_regular_file() && hasAscExtension(entry.path()))
                files.push_back(entry.path());
        }
    } else {
        for (const auto& entry : fs::directory_iterator(input)) {
            if (entry.is_regular_file() && hasAscExtension(entry.path()))
                files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());
}

int main(int argc, char* argv[]) {
    if (argc < 3 || argc > 5) {
        printUsage(argv[0]);
        return 1;
    }

    const fs::path inputPath = argv[1];
    const fs::path outputPath = argv[2];
    double targetSize = 20.0;
    bool recursive = false;

    for (int i = 3; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--recursive") {
            recursive = true;
        } else {
            try {
                targetSize = std::stod(argument);
            } catch (...) {
                std::cerr << "Tamaño inválido: " << argument << '\n';
                return 1;
            }
        }
    }

    if (targetSize <= 0.0) {
        std::cerr << "El tamaño debe ser mayor que cero.\n";
        return 1;
    }

    if (!fs::exists(inputPath)) {
        std::cerr << "La ruta no existe: " << inputPath << '\n';
        return 1;
    }

    std::vector<fs::path> ascFiles;
    try {
        collectAscFiles(inputPath, recursive, ascFiles);
    } catch (const fs::filesystem_error& error) {
        std::cerr << "Error recorriendo la carpeta: " << error.what() << '\n';
        return 1;
    }

    if (ascFiles.empty()) {
        std::cerr << "No se encontraron archivos .asc.\n";
        return 1;
    }

    Mesh mesh;
    Normal desired{0.0, 0.0, 0.0};
    std::size_t gridCount = 0;
    std::size_t cloudCount = 0;
    std::size_t pointCount = 0;

    for (const fs::path& path : ascFiles) {
        GridData grid;
        std::vector<Point> points;

        if (parseGrid(path, grid)) {
            appendGrid(grid, mesh);
            desired.z += 1.0;  // las rejillas son campos de altura hacia +z
            ++gridCount;
        } else if (parsePointCloud(path, points)) {
            const double cell = estimateCellSize(points);
            meshPointCloud(points, cell, mesh);
            pointCount += points.size();
            for (const Point& p : points) {
                desired.x += p.n.x;
                desired.y += p.n.y;
                desired.z += p.n.z;
            }
            ++cloudCount;
        } else {
            std::cerr << "Archivo omitido: " << path.filename().string() << '\n';
        }
    }

    if (mesh.vertices.empty() || mesh.faces.empty()) {
        std::cerr << "No se pudo reconstruir ninguna superficie.\n";
        return 1;
    }

    finalizeMesh(mesh, desired);
    centerScale(mesh, targetSize);

    if (!writeObj(outputPath, mesh)) {
        std::cerr << "No se pudo crear: " << outputPath << '\n';
        return 1;
    }

    std::cout << "OBJ generado: " << outputPath << '\n'
              << "Rejillas convertidas: " << gridCount << '\n'
              << "Nubes de puntos convertidas: " << cloudCount
              << " (" << pointCount << " puntos)\n"
              << "Vértices: " << mesh.vertices.size() << '\n'
              << "Caras: " << mesh.faces.size() << '\n'
              << "Escala máxima: " << targetSize << '\n';
    return 0;
}
