// =============================================================================
//  Sistema Solar 3D — Modern OpenGL (Core Profile 3.3)
//  Libraries: GLEW, GLFW, GLM
//
//  Escena:
//   • Sol en el centro (esfera grande, shader de emisión pura)
//   • 8 planetas orbitando con diferentes colores, tamaños y velocidades
//   • Anillos orbitales por cada planeta (GL_LINE_LOOP)
//   • Anillos de la Vía Láctea (anillos grandes externos, tono violáceo)
//   • Iluminación Phong difusa + ambiental (fuente de luz = Sol)
//   • Profundidad (depth test) habilitada durante toda la escena
// =============================================================================

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
//  Dimensiones de ventana
// ---------------------------------------------------------------------------
constexpr int WINDOW_WIDTH = 1200;
constexpr int WINDOW_HEIGHT = 800;

// ---------------------------------------------------------------------------
//  GLSL — Vertex Shader (planetas y sol)
//  Atributos:
//    location 0 → aPos    (vec3) posición del vértice
//    location 1 → aNormal (vec3) normal del vértice
//  Uniformes:
//    model, view, projection → matrices MVP
//  Salidas al fragment shader:
//    FragPos  → posición en world-space (para iluminación)
//    Normal   → normal transformada
// ---------------------------------------------------------------------------
const char *sphereVertSrc = R"(
    #version 330 core

    layout(location = 0) in vec3 aPos;
    layout(location = 1) in vec3 aNormal;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    out vec3 FragPos;
    out vec3 Normal;

    void main()
    {
        // Posición en world-space para cálculo de iluminación
        vec4 worldPos = model * vec4(aPos, 1.0);
        FragPos = vec3(worldPos);

        // Normal transformada (sin escala no uniforme, por simplicidad usamos mat3(model))
        Normal = mat3(transpose(inverse(model))) * aNormal;

        gl_Position = projection * view * worldPos;
    }
)";

// ---------------------------------------------------------------------------
//  GLSL — Fragment Shader (planetas): Phong Diffuse + Ambient
//  Uniformes:
//    objectColor  → color base del planeta
//    lightPos     → posición de la fuente de luz (el Sol)
//    emissive     → si es 1.0, no calcula iluminación (para el Sol)
// ---------------------------------------------------------------------------
const char *sphereFragSrc = R"(
    #version 330 core

    in vec3 FragPos;
    in vec3 Normal;

    out vec4 FragColor;

    uniform vec3 objectColor;
    uniform vec3 lightPos;
    uniform float emissive;   // 1.0 = emisivo (sol), 0.0 = con Phong

    void main()
    {
        if (emissive > 0.5)
        {
            // El Sol emite su propio color sin sombreado
            FragColor = vec4(objectColor, 1.0);
            return;
        }

        // --- Iluminación Phong ---
        vec3 norm     = normalize(Normal);
        vec3 lightDir = normalize(lightPos - FragPos);

        // Componente ambiental: el espacio tiene algo de luz indirecta
        float ambientStrength = 0.15;
        vec3  ambient = ambientStrength * objectColor;

        // Componente difusa: depende del ángulo entre normal y dirección de luz
        float diff    = max(dot(norm, lightDir), 0.0);
        vec3  diffuse = diff * objectColor;

        // Color final = ambiente + difuso
        vec3 result = ambient + diffuse;
        FragColor = vec4(result, 1.0);
    }
)";

// ---------------------------------------------------------------------------
//  GLSL — Vertex Shader (líneas orbitales y Vía Láctea)
// ---------------------------------------------------------------------------
const char *lineVertSrc = R"(
    #version 330 core

    layout(location = 0) in vec3 aPos;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main()
    {
        gl_Position = projection * view * model * vec4(aPos, 1.0);
    }
)";

// ---------------------------------------------------------------------------
//  GLSL — Fragment Shader (líneas): color sólido con alpha
// ---------------------------------------------------------------------------
const char *lineFragSrc = R"(
    #version 330 core

    out vec4 FragColor;
    uniform vec3 lineColor;

    void main()
    {
        FragColor = vec4(lineColor, 1.0);
    }
)";

// ===========================================================================
//  Estructuras
// ===========================================================================

struct SphereMesh {
  std::vector<float> vertices; // interleaved: x,y,z, nx,ny,nz
  std::vector<unsigned int> indices;
};

struct LineMesh {
  std::vector<float> vertices; // x,y,z por punto,
};

struct GPUSphereBuf {
  GLuint VAO, VBO, EBO;
  GLsizei indexCount;
};

struct GPULineBuf {
  GLuint VAO, VBO;
  GLsizei vertexCount;
};

// Descripción de un planeta
struct Planet {
  std::string name;
  float orbitRadius;  // distancia al Sol (unidades de escena)
  float size;         // radio de la esfera
  float orbitSpeed;   // velocidad angular (rad/s)
  glm::vec3 color;    // color del shader
  float selfRotSpeed; // velocidad de rotación propia
};

// ===========================================================================
//  Generador de esfera completa con normales
//  phi   ∈ [0, PI]     → stacks + 1 anillos
//  theta ∈ [0, 2*PI]   → slices + 1 columnas
//  Vértices interleaved: [x,y,z, nx,ny,nz] (normal = dirección del radio)
// ===========================================================================
SphereMesh generateSphere(float radius, int stacks, int slices) {
  SphereMesh mesh;
  const float PI = 3.14159265358979323846f;

  for (int i = 0; i <= stacks; ++i) {
    float phi = PI * static_cast<float>(i) / static_cast<float>(stacks);

    for (int j = 0; j <= slices; ++j) {
      float theta =
          2.0f * PI * static_cast<float>(j) / static_cast<float>(slices);

      float x = std::sin(phi) * std::cos(theta);
      float y = std::cos(phi);
      float z = std::sin(phi) * std::sin(theta);

      // Posición
      mesh.vertices.push_back(radius * x);
      mesh.vertices.push_back(radius * y);
      mesh.vertices.push_back(radius * z);

      // Normal (normalizada = igual a la dirección unitaria)
      mesh.vertices.push_back(x);
      mesh.vertices.push_back(y);
      mesh.vertices.push_back(z);
    }
  }

  // Índices: dos triángulos por celda
  for (int i = 0; i < stacks; ++i) {
    for (int j = 0; j < slices; ++j) {
      unsigned int A = static_cast<unsigned int>(i * (slices + 1) + j);
      unsigned int B = static_cast<unsigned int>(i * (slices + 1) + j + 1);
      unsigned int C = static_cast<unsigned int>((i + 1) * (slices + 1) + j);
      unsigned int D =
          static_cast<unsigned int>((i + 1) * (slices + 1) + j + 1);

      mesh.indices.push_back(A);
      mesh.indices.push_back(B);
      mesh.indices.push_back(C);

      mesh.indices.push_back(B);
      mesh.indices.push_back(D);
      mesh.indices.push_back(C);
    }
  }

  return mesh;
}

// ===========================================================================
//  Generador de anillo (círculo) en el plano XZ
//  Usado para órbitas y anillos de la Vía Láctea
// ===========================================================================
LineMesh generateRing(float radius, int segments) {
  LineMesh mesh;
  const float PI = 3.14159265358979323846f;

  for (int i = 0; i <= segments; ++i) {
    float theta =
        2.0f * PI * static_cast<float>(i) / static_cast<float>(segments);
    mesh.vertices.push_back(radius * std::cos(theta)); // x
    mesh.vertices.push_back(0.0f);                     // y = 0 (plano XZ)
    mesh.vertices.push_back(radius * std::sin(theta)); // z
  }

  return mesh;
}

// ===========================================================================
//  Upload de esfera al GPU
// ===========================================================================
GPUSphereBuf uploadSphere(const SphereMesh &mesh) {
  GPUSphereBuf buf;
  buf.indexCount = static_cast<GLsizei>(mesh.indices.size());

  glGenVertexArrays(1, &buf.VAO);
  glGenBuffers(1, &buf.VBO);
  glGenBuffers(1, &buf.EBO);

  glBindVertexArray(buf.VAO);

  glBindBuffer(GL_ARRAY_BUFFER, buf.VBO);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(float)),
               mesh.vertices.data(), GL_STATIC_DRAW);

  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buf.EBO);
  glBufferData(
      GL_ELEMENT_ARRAY_BUFFER,
      static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(unsigned int)),
      mesh.indices.data(), GL_STATIC_DRAW);

  // Atributo 0: posición (vec3), stride = 6 floats
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
  glEnableVertexAttribArray(0);

  // Atributo 1: normal (vec3), offset = 3 floats
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                        (void *)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);

  glBindVertexArray(0);

  return buf;
}

// ===========================================================================
//  Upload de línea/anillo al GPU
// ===========================================================================
GPULineBuf uploadLine(const LineMesh &mesh) {
  GPULineBuf buf;
  buf.vertexCount = static_cast<GLsizei>(mesh.vertices.size() / 3);

  glGenVertexArrays(1, &buf.VAO);
  glGenBuffers(1, &buf.VBO);

  glBindVertexArray(buf.VAO);

  glBindBuffer(GL_ARRAY_BUFFER, buf.VBO);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(float)),
               mesh.vertices.data(), GL_STATIC_DRAW);

  // Atributo 0: posición (vec3)
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)0);
  glEnableVertexAttribArray(0);

  glBindVertexArray(0);

  return buf;
}

// ===========================================================================
//  Compilar y enlazar shaders
// ===========================================================================
GLuint compileShader(GLenum type, const char *source) {
  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &source, nullptr);
  glCompileShader(shader);

  int success;
  char infoLog[512];
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
  if (!success) {
    glGetShaderInfoLog(shader, 512, nullptr, infoLog);
    std::cerr << "SHADER COMPILATION ERROR:\n" << infoLog << "\n";
  }

  return shader;
}

GLuint createProgram(const char *vertSrc, const char *fragSrc) {
  GLuint vert = compileShader(GL_VERTEX_SHADER, vertSrc);
  GLuint frag = compileShader(GL_FRAGMENT_SHADER, fragSrc);

  GLuint program = glCreateProgram();
  glAttachShader(program, vert);
  glAttachShader(program, frag);
  glLinkProgram(program);

  int success;
  char infoLog[512];
  glGetProgramiv(program, GL_LINK_STATUS, &success);
  if (!success) {
    glGetProgramInfoLog(program, 512, nullptr, infoLog);
    std::cerr << "PROGRAM LINK ERROR:\n" << infoLog << "\n";
  }

  glDeleteShader(vert);
  glDeleteShader(frag);

  return program;
}

// ===========================================================================
//  Callback de resize
// ===========================================================================
void framebufferSizeCallback(GLFWwindow * /*window*/, int width, int height) {
  glViewport(0, 0, width, height);
}

// ===========================================================================
//  Función auxiliar: dibuja una esfera con su matrix modelo
// ===========================================================================
void drawSphere(GLuint prog, const GPUSphereBuf &sphere, const glm::mat4 &model,
                const glm::mat4 &view, const glm::mat4 &proj,
                const glm::vec3 &color, const glm::vec3 &lightPos,
                float emissive) {
  glUseProgram(prog);
  glUniformMatrix4fv(glGetUniformLocation(prog, "model"), 1, GL_FALSE,
                     glm::value_ptr(model));
  glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE,
                     glm::value_ptr(view));
  glUniformMatrix4fv(glGetUniformLocation(prog, "projection"), 1, GL_FALSE,
                     glm::value_ptr(proj));
  glUniform3fv(glGetUniformLocation(prog, "objectColor"), 1,
               glm::value_ptr(color));
  glUniform3fv(glGetUniformLocation(prog, "lightPos"), 1,
               glm::value_ptr(lightPos));
  glUniform1f(glGetUniformLocation(prog, "emissive"), emissive);

  glBindVertexArray(sphere.VAO);
  glDrawElements(GL_TRIANGLES, sphere.indexCount, GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);
}

// ===========================================================================
//  Función auxiliar: dibuja un anillo (línea)
// ===========================================================================
void drawRing(GLuint prog, const GPULineBuf &ring, const glm::mat4 &model,
              const glm::mat4 &view, const glm::mat4 &proj,
              const glm::vec3 &color) {
  glUseProgram(prog);
  glUniformMatrix4fv(glGetUniformLocation(prog, "model"), 1, GL_FALSE,
                     glm::value_ptr(model));
  glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE,
                     glm::value_ptr(view));
  glUniformMatrix4fv(glGetUniformLocation(prog, "projection"), 1, GL_FALSE,
                     glm::value_ptr(proj));
  glUniform3fv(glGetUniformLocation(prog, "lineColor"), 1,
               glm::value_ptr(color));

  glBindVertexArray(ring.VAO);
  glDrawArrays(GL_LINE_STRIP, 0, ring.vertexCount);
  glBindVertexArray(0);
}

// ===========================================================================
//  main
// ===========================================================================
int main() {
  // -------------------------------------------------------------------------
  //  GLFW
  // -------------------------------------------------------------------------
  if (!glfwInit()) {
    std::cerr << "Failed to initialise GLFW\n";
    return -1;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  GLFWwindow *window =
      glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Sistema Solar 3D — OpenGL",
                       nullptr, nullptr);
  if (!window) {
    std::cerr << "Failed to create GLFW window\n";
    glfwTerminate();
    return -1;
  }

  glfwMakeContextCurrent(window);
  glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

  // -------------------------------------------------------------------------
  //  GLEW
  // -------------------------------------------------------------------------
  glewExperimental = GL_TRUE;
  if (glewInit() != GLEW_OK) {
    std::cerr << "Failed to initialise GLEW\n";
    return -1;
  }

  // -------------------------------------------------------------------------
  //  Estado global de OpenGL
  // -------------------------------------------------------------------------
  glEnable(GL_DEPTH_TEST); // Test de profundidad: oculta superficies traseras
  glViewport(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);

  // ❶ PRIMERA PASADA (wireframe con profundidad) — activa solo al inicio
  //    para que se vea la malla con profundidad antes de los shaders sólidos.
  //    En el render loop definitivo lo dejamos en modo fill (sólido con
  //    shaders).
  // Nota: lo dejamos en GL_FILL para usar directamente los shaders Phong.
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

  // -------------------------------------------------------------------------
  //  Compilar programas de shader
  // -------------------------------------------------------------------------
  GLuint sphereProg = createProgram(sphereVertSrc, sphereFragSrc);
  GLuint lineProg = createProgram(lineVertSrc, lineFragSrc);

  // -------------------------------------------------------------------------
  //  Generar y subir geometría de esfera (compartida, se escala por uniform)
  // -------------------------------------------------------------------------
  SphereMesh sphereMesh = generateSphere(1.0f, 40, 64); // radio unitario
  GPUSphereBuf sphereBuf = uploadSphere(sphereMesh);

  std::cout << "Esfera mesh: " << sphereMesh.vertices.size() / 6
            << " vértices, " << sphereMesh.indices.size() / 3
            << " triángulos\n";

  // -------------------------------------------------------------------------
  //  Definición de planetas del Sistema Solar
  //  Tamaños y distancias son representativos (no a escala real)
  // -------------------------------------------------------------------------
  //   nombre   órbita  tamaño  velOrbital  color (RGB) velRotProp
  std::vector<Planet> planets = {
      {"Mercurio", 3.5f, 0.22f, 1.60f, {0.75f, 0.74f, 0.72f}, 4.0f},
      {"Venus", 5.0f, 0.38f, 1.17f, {0.95f, 0.70f, 0.30f}, 3.0f},
      {"Tierra", 6.8f, 0.42f, 1.00f, {0.20f, 0.52f, 0.88f}, 3.5f},
      {"Marte", 8.8f, 0.30f, 0.81f, {0.85f, 0.32f, 0.15f}, 3.4f},
      {"Jupiter", 12.5f, 0.90f, 0.44f, {0.85f, 0.68f, 0.45f}, 8.0f},
      {"Saturno", 16.5f, 0.75f, 0.33f, {0.92f, 0.82f, 0.55f}, 7.5f},
      {"Urano", 20.5f, 0.60f, 0.23f, {0.45f, 0.82f, 0.90f}, 5.0f},
      {"Neptuno", 24.5f, 0.58f, 0.18f, {0.20f, 0.40f, 0.90f}, 4.8f},
  };

  // -------------------------------------------------------------------------
  //  Generar y subir anillos orbitales (uno por planeta)
  // -------------------------------------------------------------------------
  std::vector<GPULineBuf> orbitRings;
  orbitRings.reserve(planets.size());
  for (const auto &p : planets) {
    LineMesh ring = generateRing(p.orbitRadius, 128);
    orbitRings.push_back(uploadLine(ring));
  }

  // -------------------------------------------------------------------------
  //  Anillos de la Vía Láctea (radios grandes, inclinados ligeramente)
  //  Simulan la banda galáctica que rodea todo el sistema
  // -------------------------------------------------------------------------
  struct GalacticRing {
    float radius;
    float tiltDeg;
    glm::vec3 color;
  };
  std::vector<GalacticRing> milkyWayDefs = {
      {32.0f, 0.0f, {0.38f, 0.28f, 0.65f}},
      {35.0f, 12.0f, {0.30f, 0.22f, 0.60f}},
      {38.0f, 25.0f, {0.48f, 0.35f, 0.72f}},
      {41.0f, 38.0f, {0.35f, 0.25f, 0.68f}},
      {44.0f, 50.0f, {0.28f, 0.20f, 0.58f}},
      {47.0f, 65.0f, {0.42f, 0.32f, 0.70f}},
      {50.0f, 80.0f, {0.32f, 0.24f, 0.62f}},
  };

  std::vector<GPULineBuf> milkyWayRings;
  milkyWayRings.reserve(milkyWayDefs.size());
  for (const auto &gd : milkyWayDefs) {
    LineMesh ring = generateRing(gd.radius, 200);
    milkyWayRings.push_back(uploadLine(ring));
  }

  // -------------------------------------------------------------------------
  //  Matrices de proyección y vista (fijas)
  // -------------------------------------------------------------------------
  glm::mat4 projection = glm::perspective(
      glm::radians(48.0f), // FOV reducido = más zoom
      static_cast<float>(WINDOW_WIDTH) / static_cast<float>(WINDOW_HEIGHT),
      0.1f, 500.0f);

  // Cámara más cerca: levemente inclinada, cubre hasta Neptuno
  glm::mat4 view =
      glm::lookAt(glm::vec3(0.0f, 14.0f, 22.0f), // posición más cercana
                  glm::vec3(0.0f, 0.0f, 0.0f),   // mira al Sol
                  glm::vec3(0.0f, 1.0f, 0.0f)    // "arriba" = eje Y
      );

  // La posición de la luz siempre está en el centro (el Sol)
  glm::vec3 lightPos(0.0f, 0.0f, 0.0f);

  // -------------------------------------------------------------------------
  //  Loop de renderizado
  // -------------------------------------------------------------------------
  while (!glfwWindowShouldClose(window)) {
    // Cerrar con ESC
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
      glfwSetWindowShouldClose(window, true);

    // Limpiar buffers
    glClearColor(0.02f, 0.02f, 0.08f, 1.0f); // fondo negro-azulado (espacio)
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float time = static_cast<float>(glfwGetTime());

    // =================================================================
    //  1. Dibujar anillos de la Vía Láctea (fondo, sin depth write)
    // =================================================================
    glm::mat4 identity = glm::mat4(1.0f);
    for (size_t i = 0; i < milkyWayRings.size(); ++i) {
      // Rotar el anillo para simular inclinación galáctica
      float tiltRad = glm::radians(milkyWayDefs[i].tiltDeg);
      glm::mat4 mw =
          glm::rotate(identity, tiltRad, glm::vec3(1.0f, 0.0f, 0.0f));
      // Ligera rotación lenta sobre Y para animar la galaxia
      mw = glm::rotate(mw, time * 0.015f, glm::vec3(0.0f, 1.0f, 0.0f));

      drawRing(lineProg, milkyWayRings[i], mw, view, projection,
               milkyWayDefs[i].color);
    }

    // =================================================================
    //  2. Dibujar anillos orbitales de los planetas
    // =================================================================
    glm::vec3 orbitColor(0.30f, 0.32f, 0.38f); // gris azulado tenue
    for (const auto &ring : orbitRings) {
      drawRing(lineProg, ring, identity, view, projection, orbitColor);
    }

    // =================================================================
    //  3. Dibujar el Sol (esfera grande, shader emisivo)
    // =================================================================
    {
      // El Sol rota levemente sobre sí mismo
      glm::mat4 sunModel = glm::scale(identity, glm::vec3(1.05f));
      sunModel =
          glm::rotate(sunModel, time * 0.20f, glm::vec3(0.0f, 1.0f, 0.0f));

      glm::vec3 sunColor(1.00f, 0.85f, 0.20f); // amarillo-naranja brillante
      drawSphere(sphereProg, sphereBuf, sunModel, view, projection, sunColor,
                 lightPos, 1.0f); // emissive = 1
    }

    // =================================================================
    //  4. Dibujar planetas (con sombreado Phong)
    // =================================================================
    for (size_t i = 0; i < planets.size(); ++i) {
      const Planet &p = planets[i];

      // Ángulo orbital actual
      float angle = time * p.orbitSpeed;

      // Posición del planeta en el plano XZ
      float px = p.orbitRadius * std::cos(angle);
      float pz = p.orbitRadius * std::sin(angle);
      glm::vec3 planetPos(px, 0.0f, pz);

      // Matrix modelo: traslada + escala por su tamaño + rotación propia
      glm::mat4 model = glm::translate(identity, planetPos);
      model = glm::scale(model, glm::vec3(p.size));
      model = glm::rotate(model, time * p.selfRotSpeed,
                          glm::vec3(0.0f, 1.0f, 0.0f));

      drawSphere(sphereProg, sphereBuf, model, view, projection, p.color,
                 lightPos, 0.0f); // Phong
    }

    glfwSwapBuffers(window);
    glfwPollEvents();
  }

  // -------------------------------------------------------------------------
  //  Cleanup
  // -------------------------------------------------------------------------
  glDeleteVertexArrays(1, &sphereBuf.VAO);
  glDeleteBuffers(1, &sphereBuf.VBO);
  glDeleteBuffers(1, &sphereBuf.EBO);

  for (auto &r : orbitRings) {
    glDeleteVertexArrays(1, &r.VAO);
    glDeleteBuffers(1, &r.VBO);
  }
  for (auto &r : milkyWayRings) {
    glDeleteVertexArrays(1, &r.VAO);
    glDeleteBuffers(1, &r.VBO);
  }

  glDeleteProgram(sphereProg);
  glDeleteProgram(lineProg);
  glfwTerminate();

  return 0;
}