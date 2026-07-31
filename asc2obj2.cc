#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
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

struct Face {
    std::size_t a{};
    std::size_t b{};
    std::size_t c{};
};

struct Normal {
    double x{};
    double y{};
    double z{};
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<Face> faces;
    std::vector<std::size_t> points;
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

static bool parsePointCloud(const fs::path& path, std::vector<Vertex>& points) {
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
        Vertex vertex;
        if (parser >> vertex.x >> vertex.y >> vertex.z) points.push_back(vertex);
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
            indices[sourceIndex] = mesh.vertices.size(); // Índices OBJ comienzan en 1.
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

static void appendPointCloud(const std::vector<Vertex>& vertices, Mesh& mesh) {
    for (const Vertex& vertex : vertices) {
        mesh.vertices.push_back(vertex);
        mesh.points.push_back(mesh.vertices.size());
    }
}

// Centra todo el conjunto, lo escala para que su dimensión mayor mida targetSize
// y redondea las coordenadas, de modo que el OBJ contenga solamente enteros.
static void centerScaleAndRound(Mesh& mesh, double targetSize) {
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
        v.x = std::llround((v.x - center.x) * scale);
        v.y = std::llround((v.y - center.y) * scale);
        v.z = std::llround((v.z - center.z) * scale);
    }
}

static Normal calculateNormal(const Vertex& a, const Vertex& b, const Vertex& c) {
    const Vertex u{b.x - a.x, b.y - a.y, b.z - a.z};
    const Vertex v{c.x - a.x, c.y - a.y, c.z - a.z};

    Normal normal{
        u.y * v.z - u.z * v.y,
        u.z * v.x - u.x * v.z,
        u.x * v.y - u.y * v.x
    };

    const double length = std::sqrt(normal.x * normal.x +
                                    normal.y * normal.y +
                                    normal.z * normal.z);
    if (length > 0.0) {
        normal.x /= length;
        normal.y /= length;
        normal.z /= length;
    } else {
        normal = {0.0, 0.0, 1.0};
    }
    return normal;
}

static bool writeObj(const fs::path& outputPath, const Mesh& mesh) {
    std::ofstream output(outputPath);
    if (!output) return false;

    output << "# ASC_TO_OBJ_INTEGER_V2 - sin objetos ni grupos\n";

    for (const Vertex& vertex : mesh.vertices) {
        output << "v "
               << static_cast<std::int64_t>(vertex.x) << ' '
               << static_cast<std::int64_t>(vertex.y) << ' '
               << static_cast<std::int64_t>(vertex.z) << '\n';
    }

    std::vector<Normal> normals;
    normals.reserve(mesh.faces.size());
    for (const Face& face : mesh.faces) {
        normals.push_back(calculateNormal(mesh.vertices[face.a - 1],
                                          mesh.vertices[face.b - 1],
                                          mesh.vertices[face.c - 1]));
    }

    for (const Normal& normal : normals) {
        output << "vn " << normal.x << ' ' << normal.y << ' ' << normal.z << '\n';
    }

    for (std::size_t i = 0; i < mesh.faces.size(); ++i) {
        const Face& face = mesh.faces[i];
        const std::size_t normalIndex = i + 1;
        output << "f "
               << face.a << "//" << normalIndex << ' '
               << face.b << "//" << normalIndex << ' '
               << face.c << "//" << normalIndex << '\n';
    }

    for (const std::size_t point : mesh.points) {
        output << "p " << point << '\n';
    }

    return true;
}

static void printUsage(const char* executable) {
    std::cerr
        << "Uso:\n  " << executable
        << " <carpeta_entrada> <salida.obj> [tamano] [--recursive]\n\n"
        << "tamano: dimensión máxima final del modelo; por defecto 100.\n"
        << "Ejemplo:\n  " << executable << " ./asc modelo.obj 200 --recursive\n";
}

int main(int argc, char* argv[]) {
    if (argc < 3 || argc > 5) {
        printUsage(argv[0]);
        return 1;
    }

    const fs::path inputDirectory = argv[1];
    const fs::path outputPath = argv[2];
    double targetSize = 100.0;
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

    if (!fs::exists(inputDirectory) || !fs::is_directory(inputDirectory)) {
        std::cerr << "La ruta no es una carpeta válida: " << inputDirectory << '\n';
        return 1;
    }

    std::vector<fs::path> ascFiles;
    try {
        if (recursive) {
            for (const auto& entry : fs::recursive_directory_iterator(inputDirectory)) {
                if (entry.is_regular_file() && hasAscExtension(entry.path()))
                    ascFiles.push_back(entry.path());
            }
        } else {
            for (const auto& entry : fs::directory_iterator(inputDirectory)) {
                if (entry.is_regular_file() && hasAscExtension(entry.path()))
                    ascFiles.push_back(entry.path());
            }
        }
    } catch (const fs::filesystem_error& error) {
        std::cerr << "Error recorriendo la carpeta: " << error.what() << '\n';
        return 1;
    }

    std::sort(ascFiles.begin(), ascFiles.end());
    if (ascFiles.empty()) {
        std::cerr << "No se encontraron archivos .asc.\n";
        return 1;
    }

    Mesh mesh;
    std::size_t convertedFiles = 0;

    for (const fs::path& path : ascFiles) {
        GridData grid;
        std::vector<Vertex> points;

        if (parseGrid(path, grid)) {
            appendGrid(grid, mesh);
            ++convertedFiles;
        } else if (parsePointCloud(path, points)) {
            appendPointCloud(points, mesh);
            ++convertedFiles;
        } else {
            std::cerr << "Archivo omitido: " << path.filename().string() << '\n';
        }
    }

    if (convertedFiles == 0 || mesh.vertices.empty()) {
        std::cerr << "No se pudo convertir ningún archivo ASC.\n";
        return 1;
    }

    centerScaleAndRound(mesh, targetSize);

    if (!writeObj(outputPath, mesh)) {
        std::cerr << "No se pudo crear: " << outputPath << '\n';
        return 1;
    }

    std::cout << "OBJ generado: " << outputPath << '\n'
              << "Archivos convertidos: " << convertedFiles << '\n'
              << "Vértices: " << mesh.vertices.size() << '\n'
              << "Caras: " << mesh.faces.size() << '\n'
              << "Escala máxima: " << targetSize << '\n';
    return 0;
}
