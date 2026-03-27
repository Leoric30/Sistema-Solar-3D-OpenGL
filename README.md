# Sistema Solar 3D - OpenGL con C++

Simulación interactiva de un sistema solar en 3D usando Modern OpenGL (Core Profile 3.3).
El proyecto dibuja un Sol emisivo, 8 planetas con rotación y órbitas, anillos de trayectoria, y una Vía Láctea de fondo.

## 🚀 Características

- OpenGL 3.3 Core Profile
- GLEW para gestión de extensiones
- GLFW para ventana y manejo de input
- GLM para operaciones de matrices y vectores
- Esferas generadas en runtime con normales (envolvente de vértices) 
- Shaders: Phong (difusa + ambiental) y emisivo
- Anillos orbitales planetarios (`GL_LINE_LOOP`) 
- Anillos de galaxia
- Control de cámara fija y con `ESC` para salir
- Depth test habilitado

## 📁 Estructura del proyecto

```
graficacion/
  ├─ CMakeLists.txt
  ├─ src/main.cpp
  ├─ build/  (generado)
```

## 🛠️ Requisitos

- Linux (prueba en Ubuntu / Debian)
- CMake >= 3.14
- Compilador compatible con C++17 (g++ 8+ / clang++)
- OpenGL 3.3+ 
- Paquetes de desarrollo:
  - `libglfw3-dev`
  - `libglew-dev`
  - `libglm-dev` (opcional, el proyecto descarga GLM si no está instalado)

## 🔧 Compilación

Desde la raíz de `graficacion`:

```bash
cd "~/Downloads/Escena 3D comprimida/Escena 3D Sistema Solar /graficacion"
mkdir -p build && cd build
cmake ..
cmake --build .
```

> Si ya hay un directorio `build`, puedes limpiar con `rm -rf build && mkdir build`.

## ▶️ Ejecución

```bash
cd "~/Downloads/Escena 3D comprimida/Escena 3D Sistema Solar /graficacion/build"
./app
```

La ventana se cierra con la tecla `ESC`.

## 🧩 Contenido principal del código

- `graficacion/src/main.cpp`:
  - Generación de malla de esfera y anillos
  - Shader pipelines
  - Lógica de órbitas y física simple (cálculo de posición por tiempo)
  - Render loop y limpieza de recursos
- `graficacion/CMakeLists.txt`: proyecto CMake + dependencias

## 📝 Propuesta de commit inicial

```bash
git add README.md
git commit -m "docs: add README for Sistema Solar 3D project"
```

## 💡 Ideas de mejoras

- Cámara libre (rotación con mouse, zoom scroll)
- Texturas para planetas y sol
- Modo animado pausable
- Efecto bloom para el Sol
- Parámetros de planetas en JSON y carga dinámica

## 📌 Licencia

Agrega tu licencia preferida (MIT, Apache 2.0, GPL, etc.) según política del repositorio.
