#ifndef MESH_HPP
#define MESH_HPP

#include <GL/freeglut.h>

#include <array>
#include <cmath>
#include <fstream>
#include <istream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

class Mesh {
  std::string filename;

  // La geometría se carga de forma perezosa: la primera vez que se dibuja
  // (o se consulta su radio) se parsea el OBJ y se compila una display list.
  mutable GLuint display_list = 0;
  mutable bool tried = false;              // evita reintentar un archivo que falló
  mutable float bounding_radius_value = 0.f;

  static std::array<float, 3> normalize(std::array<float, 3> v) {
    const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len > 1e-9f) {
      v[0] /= len;
      v[1] /= len;
      v[2] /= len;
    }
    return v;
  }

  // Los índices OBJ son 1-based; los negativos son relativos al final
  // (convención OBJ: -1 == último elemento).
  static int index_of(const std::string& s, std::size_t count) {
    const int v = std::stoi(s);
    return v < 0 ? v + static_cast<int>(count) : v - 1;
  }

  static void push_vertex(std::vector<float>& data,
                          const std::array<float, 3>& p,
                          const std::array<float, 3>& n) {
    data.push_back(p[0]); data.push_back(p[1]); data.push_back(p[2]);
    data.push_back(n[0]); data.push_back(n[1]); data.push_back(n[2]);
  }

  // Triangula polígonos con abanico (fan): f v1 v2 v3 v4 => (v1,v2,v3)+(v1,v3,v4).
  // Si la cara no trae normales, se calcula una normal plana con el producto
  // cruzado de dos aristas (iluminación plana).
  static void add_triangle(std::vector<float>& data,
                           const std::vector<std::array<float, 3>>& positions,
                           const std::vector<std::array<float, 3>>& normals,
                           int a, int b, int c, int na, int nb, int nc) {
    if (na >= 0 && nb >= 0 && nc >= 0) {
      push_vertex(data, positions[a], normals[na]);
      push_vertex(data, positions[b], normals[nb]);
      push_vertex(data, positions[c], normals[nc]);
      return;
    }

    const auto& pa = positions[a];
    const auto& pb = positions[b];
    const auto& pc = positions[c];

    const std::array<float, 3> u = {pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]};
    const std::array<float, 3> w = {pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]};

    const std::array<float, 3> n = normalize({
      u[1] * w[2] - u[2] * w[1],
      u[2] * w[0] - u[0] * w[2],
      u[0] * w[1] - u[1] * w[0],
    });

    push_vertex(data, pa, n);
    push_vertex(data, pb, n);
    push_vertex(data, pc, n);
  }

  // Un vértice de cara puede venir como "v", "v/vt", "v//vn" o "v/vt/vn";
  // aquí solo importan posición y normal (las coordenadas de textura se ignoran).
  static void parse_into(const std::string& path, std::vector<float>& data) {
    std::ifstream in(path);
    if (!in)
      throw std::runtime_error("no se pudo abrir el archivo obj: " + path);

    std::vector<std::array<float, 3>> positions;
    std::vector<std::array<float, 3>> normals;

    std::string line;
    while (std::getline(in, line)) {
      std::istringstream ls(line);
      std::string tag;
      if (!(ls >> tag))
        continue;

      if (tag == "v") {
        std::array<float, 3> p = {};
        if (ls >> p[0] >> p[1] >> p[2])
          positions.push_back(p);
      } else if (tag == "vn") {
        std::array<float, 3> n = {};
        if (ls >> n[0] >> n[1] >> n[2])
          normals.push_back(normalize(n));
      } else if (tag == "f") {
        std::vector<int> verts;
        std::vector<int> norms;
        std::string tok;
        while (ls >> tok) {
          const std::size_t s1 = tok.find('/');
          const std::string pos = tok.substr(0, s1);
          verts.push_back(index_of(pos, positions.size()));

          // Solo la parte después del segundo '/' es la normal; "v/vt" no trae normal.
          int ni = -1;
          if (s1 != std::string::npos) {
            const std::size_t s2 = tok.find('/', s1 + 1);
            if (s2 != std::string::npos) {
              const std::string nrm = tok.substr(s2 + 1);
              if (!nrm.empty())
                ni = index_of(nrm, normals.size());
            }
          }
          norms.push_back(ni);
        }

        for (std::size_t i = 1; i + 1 < verts.size(); ++i)
          add_triangle(data, positions, normals, verts[0], verts[i], verts[i + 1],
                       norms[0], norms[i], norms[i + 1]);
      }
    }
  }

  // Una display list captura los glVertex/glNormal, pero NO el color actual,
  // así que draw_pick puede repintar la malla con colores de picking.
  void compile(const std::vector<float>& data) const {
    display_list = glGenLists(1);
    if (display_list == 0)
      return;

    glNewList(display_list, GL_COMPILE);
    glBegin(GL_TRIANGLES);
    for (std::size_t i = 0; i + 5 < data.size(); i += 6) {
      glNormal3f(data[i + 3], data[i + 4], data[i + 5]);
      glVertex3f(data[i], data[i + 1], data[i + 2]);
    }
    glEnd();
    glEndList();
  }

  void release() {
    if (display_list) {
      glDeleteLists(display_list, 1);
      display_list = 0;
    }
  }

  // Carga perezosa: se ejecuta la primera vez que se usa. Si el archivo falta
  // o el parseo falla, se marca como "probado" y el mesh dibuja nada.
  void ensure_loaded() const {
    if (display_list || tried)
      return;
    tried = true;

    std::vector<float> data;
    try {
      parse_into(filename, data);
    } catch (const std::exception&) {
      return;
    }

    float r2 = 0.f;
    for (std::size_t i = 0; i + 2 < data.size(); i += 6) {
      const float d2 = data[i] * data[i] + data[i + 1] * data[i + 1] + data[i + 2] * data[i + 2];
      if (d2 > r2)
        r2 = d2;
    }
    bounding_radius_value = std::sqrt(r2);

    if (!data.empty())
      compile(data);
  }

public:
  static constexpr std::string_view name = "mesh";

  Mesh() = default;

  // Solo guarda la referencia al archivo; no lee nada del disco todavía.
  explicit Mesh(std::string path) : filename(std::move(path)) {}

  ~Mesh() {
    release();
  }

  // La copia NO comparte la display list (evita dobles glDeleteLists): la copia
  // queda sin cargar y re-lee el archivo en su primer draw().
  Mesh(const Mesh& other) : filename(other.filename) {}

  Mesh& operator=(const Mesh& other) {
    if (this != &other) {
      release();
      filename = other.filename;
      display_list = 0;
      tried = false;
      bounding_radius_value = 0.f;
    }
    return *this;
  }

  // El movimiento transfiere la display list sin copiarla ni recompilarla.
  Mesh(Mesh&& other) noexcept :
    filename(std::move(other.filename)),
    display_list(other.display_list),
    tried(other.tried),
    bounding_radius_value(other.bounding_radius_value) {
    other.display_list = 0;
  }

  Mesh& operator=(Mesh&& other) noexcept {
    if (this != &other) {
      release();
      filename = std::move(other.filename);
      display_list = other.display_list;
      tried = other.tried;
      bounding_radius_value = other.bounding_radius_value;
      other.display_list = 0;
    }
    return *this;
  }

  void draw() const {
    ensure_loaded();
    if (display_list)
      glCallList(display_list);
  }

  float bounding_radius() const {
    ensure_loaded();
    return bounding_radius_value;
  }

  // La serialización solo escribe la ruta; la geometría nunca viaja en el
  // archivo de escena (el OBJ externo es la única fuente de verdad).
  void serialize(std::ostream& os) const {
    os << filename;
  }

  // Deserializar solo restaura la referencia (no toca el disco).
  static Mesh deserialize(std::istream& is) {
    std::string path;
    is >> path;
    return Mesh(std::move(path));
  }
};

#endif
