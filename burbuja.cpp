
// =====================================================================
//
// Base: raytracing_original_ppm.cpp
//
// Formulas:
//   P = O + tD ............. TraceRay      ("calcula interseccion")
//   N = (P-C)/|P-C| ........ TraceRay      ("Normal de la esfera")
//   f = 1 - dot(N,V) ....... ColorBurbuja  ("FACTOR ANGULAR")
//   mezcla alfa ............ MezclarAlpha  ("C = alpha*Cb + (1-alpha)*Cd")
//   color detras ........... ColorBurbuja  ("COLOR DETRAS")
//   brillo especular ....... ColorBurbuja  ("BRILLO ESPECULAR")
// =====================================================================
#include <iostream>
#include <cmath>
#include <vector>
#include <limits>
#include <string>
#include <algorithm>
#include <fstream>  
#include <chrono>
#ifndef NOMINMAX    
#define NOMINMAX 
#endif
#include <windows.h> // ventana para mostrar la imagen

using namespace std;

//canvas = la imagen donde se dibuja con pixeles la escena 3d
int Cw = 500;
int Ch = 500;

//viewport = plano en coordenadas donde se proyecta la escena 3D
const double Vw = 1.0;
const double Vh = 1.0;

//distancia entre la camara y el viewport
const double d = 1.0;

// busca intersecciones sin establecer un limite
const double inf = numeric_limits<double>::infinity();

// cantidad de rebotes de reflexion 
const int recursion_depth = 3;

//rotacion del eje x
const double camera_pitch = 0.0;

//rotacion del eje y
const double camera_yaw = 20.0;

//rotacion del eje z
const double camera_roll = 0.0;

//representa puntos y direcciones en coordenadas 3d
struct Vector3 {
    double x, y, z;
};

// almacena componentes RGB de un color
struct Color {
    int r, g, b;
};

//define esfera y reflexion de una esfera
struct Sphere {
    Vector3 center; 
    double radio; //distancia desde el centro hasta la superficie
    Color color;
    int specular; // brillo
    double reflective;


    int es_burbuja = 0;    // 1 = usar ColorBurbuja() en vez del sombreado normal
    double alpha = 1.0;    // OPACIDAD en [0,1]: 0 = invisible, 1 = opaca
    int iridiscente = 0;   // 1 = color segun el angulo N-V; 0 = color plano
    double brillo = 0.0;   // peso del brillo especular sumado encima (0 = apagado)
};

// define triangulo mediante sus vertices, color y reflexion
struct Triangle {
    Vector3 v0, v1, v2;
    Color color;
    int specular;
    double reflective;
};

// Representa una fuente de luz con su tipo, intensidad, posicion y direccion
struct Light {
    string type;
    double intensity;
    Vector3 position;
    Vector3 direction;
};

Color background_color = {0, 0, 0};


Sphere sphere1 = {
    {0, -1, 3},  //centro en coordenadas
    1,           //radio
    {255, 0, 0}, //rojo
    500,         //brillo especular
    0.2          //reflejo
};

//esfera derecha
Sphere sphere2 = {
    {2, 0, 4},
    1,
    {0, 0, 255},
    500,
    0.3
};

//esfera izquierda
Sphere sphere3 = {
    {-2, 0, 4},
    1,
    {0, 255, 0},
    10,
    0.4
};

//esfera del piso
Sphere sphere4 = {
    {0, -5001, 0},
    5000,
    {255, 255, 0},
    1000,
    0.5
};

Triangle triangle1 = {
    {-1.5, -0.5, 8},  // vertice 0
    {1.5, -0.5, 8},   // vertice 1
    {0, 2, 5},        // vertice 2
    {255, 255, 0},
    500,
    0.2
};

Sphere burbuja = {
    {1.3, 0.35, 2.6},  // centro
    0.55,              // radio
    {235, 235, 235},   // color plano (casi blanco) para los modos sin iridiscencia
    300,               // exponente especular s: brillo concentrado
    0.0,               // sin reflejo recursivo
    1,                 // es_burbuja
    0.4,               // alpha (opacidad)
    1,                 // iridiscente
    1.0                // brillo
};

vector<Sphere> spheres = {sphere1, sphere2, sphere3, sphere4};
vector<Triangle> triangles = {triangle1};

//ambiental = ilumina todas las superficies sin importar su orientacion
Light light1 = {
    "ambient",
    0.2,
    {0, 0, 0},
    {0, 0, 0}
};

// puntual = emite luz desde una posicion especifica
Light light2 = {
    "point",
    0.6,
    {2, 1, 0},
    {0, 0, 0}
};

// direccional = todos los puntos utilizan la misma direccion hacia la luz
Light light3 = {
    "directional",
    0.2,
    {0, 0, 0},
    {1, 4, 4}
};

vector<Light> lights = {light1, light2, light3};


// OPERACIONES CON VECTORES

// Producto punto: permite calcular angulos, iluminacion e intersecciones
double dot(Vector3 A, Vector3 B) {
    return A.x * B.x + A.y * B.y + A.z * B.z;
}

//Resta dos vectores o calcula la direccion entre dos puntos
Vector3 subtract(Vector3 A, Vector3 B) {
    return {A.x - B.x, A.y - B.y, A.z - B.z};
}

//Suma dos vectores componente por componente
Vector3 add(Vector3 A, Vector3 B) {
    return {A.x + B.x, A.y + B.y, A.z + B.z};
}

// Multiplica un vector por un escalar
Vector3 multiply(Vector3 V, double k) {
    return {k * V.x, k * V.y, k * V.z};
}

// Divide cada componente de un vector por un escalar. normaliza vectores
Vector3 divide(Vector3 V, double k) {
    return {V.x / k, V.y / k, V.z / k};
}

// Calcula la magnitud de un vector
double length(Vector3 V) {
    return sqrt(dot(V, V));
}

// se utiliza para calcular la normal del triángulo y para determinar si un rayo intersecta su superficie.
Vector3 cross(Vector3 A, Vector3 B) {
    return {
        A.y * B.z - A.z * B.y,
        A.z * B.x - A.x * B.z,
        A.x * B.y - A.y * B.x
    };
}

// convierte coordenadas de canvas a viewport 
Vector3 CanvasToViewport(int x, int y) {
    return {x * Vw / Cw, y * Vh / Ch, d};
}

// rota la direccion del rayo
Vector3 RotateCameraRay(Vector3 D) {

    const double pi = acos(-1.0);

    //convierte angulos de grados a radianes
    //rotacion del eje x 
    double pitch = camera_pitch * pi / 180.0;

    //rotacion del eje y 
    double yaw = camera_yaw * pi / 180.0;

    //rotacion del eje z
    double roll = camera_roll * pi / 180.0;

    // Rotacion alrededor del eje X: modifica Y y Z
    D = {D.x, D.y * cos(pitch) - D.z * sin(pitch), D.y * sin(pitch) + D.z * cos(pitch)};

    // Rotacion alrededor del eje Y: modifica X y Z
    D = {D.x * cos(yaw) + D.z * sin(yaw), D.y, -D.x * sin(yaw) + D.z * cos(yaw)};

    // Rotacion alrededor del eje Z: modifica X y Y
    D = {D.x * cos(roll) - D.y * sin(roll), D.x * sin(roll) + D.y * cos(roll), D.z};
    return D;  //direccion del rayo despues de rotar la camara
}


// INTERSECCION RAYO-ESFERA

// Almacena los parametros de interseccion de entrada y salida
struct Intersection {
    double t1, t2;
};

// Determina si un rayo atraviesa una esfera 
Intersection IntersectRaySphere(Vector3 O, Vector3 D, Sphere sphere) {

    //radio esfera
    double r = sphere.radio;

    //calcula el vector desde el centro de la esfera hasta el origen del rayo
    Vector3 CO = subtract(O, sphere.center);

    double a = dot(D, D);
    double b = 2 * dot(CO, D);
    double c = dot(CO, CO) - r * r;

    //calcula el discriminante de la ecuacion cuadratica
    // menor 0: no intersecta
    // igual 0: toca la esfera en un punto
    // mayor 0: existen dos soluciones reales
    double discriminant = b * b - 4 * a * c;

    //verifica si hay interseccion con esfera
    if (discriminant < 0) {
        return {inf, inf};
    }

    //resuelve las 2 posibles intersecciones con la ecuacion cuadratica
    double t1 = (-b + sqrt(discriminant)) / (2 * a);
    double t2 = (-b - sqrt(discriminant)) / (2 * a);

    return {t1, t2};
}


// INTERSECCION RAYO-TRIANGULO

// calcula la intersección de un rayo con un triángulo utilizando productos punto y cruz.
double IntersectRayTriangle(Vector3 O, Vector3 D, Triangle triangle) {

    // Calcula 2 lados del triángulo desde vertice v0
    Vector3 edge1 = subtract(triangle.v1, triangle.v0);
    Vector3 edge2 = subtract(triangle.v2, triangle.v0);

    //comprueba si el rayo es paralelo al plano del triángulo
    Vector3 H = cross(D, edge2);
    double a = dot(edge1, H);

      // Si a esta cerca de cero, el rayo es paralelo o casi paralelo al plano
    if (abs(a) < 0.000001) {
        return inf;
    }

    double f = 1.0 / a; //inverso de a
    Vector3 S = subtract(O, triangle.v0); // vector desde v0 al origen

    // primera coordenada baricentrica
    double u = f * dot(S, H);

    // descarta intersecciones fuera del triangulo
    if (u < 0.0 || u > 1.0) {
        return inf;
    }

    Vector3 Q = cross(S, edge1);

    // segunda coordenada baricentrica
    double v = f * dot(D, Q);

    // Para estar dentro del triangulo: u >= 0, v >= 0 y u+v <= 1
    if (v < 0.0 || u + v > 1.0) {
        return inf;
    }

    double t = f * dot(edge2, Q);

    // Acepta la interseccion si esta delante del origen del rayo
    if (t > 0.000001) {
        return t;
    }

    return inf; //no hubo interseccion
}


// INTERSECCION MAS CERCANA

// Guarda el objeto intersectado mas cercano y el parametro t

struct ClosestResult {
    Sphere* sphere;     // apunta a la esfera intersectada
    Triangle* triangle; //apunta al triangulo intersectado
    double t;           //parametro de la interseccion mas cercana
};

// Busca la interseccion valida mas cercana entre todos los objetos
// Parametro opcional ignorar_transparentes (por defecto false =
// comportamiento original). Los rayos de SOMBRA lo ponen en true para que una
// burbuja semitransparente no bloquee la luz como si fuera solida.
// (Transparencia vista desde la camara != transmision de luz para sombras.)
ClosestResult ClosestIntersection(Vector3 O, Vector3 D, double t_min, double t_max,
                                  bool ignorar_transparentes = false) {

    double closest_t = inf;
    Sphere* closest_sphere = nullptr;
    Triangle* closest_triangle = nullptr;

    //recorre las esferas
    for (Sphere& sphere : spheres) {

        // En rayos de sombra se salta la burbuja si no es opaca.
        if (ignorar_transparentes && sphere.es_burbuja && sphere.alpha < 1.0) {
            continue;
        }

        Intersection result = IntersectRaySphere(O, D, sphere);

        double t1 = result.t1; //interseccion1
        double t2 = result.t2; //interseccion2

        // Verifica que t1 este dentro del intervalo y sea la mas cercana
        if (t_min <= t1 && t1 <= t_max && t1 < closest_t) {
            closest_t = t1;
            closest_sphere = &sphere;
            closest_triangle = nullptr;
        }

        // Verifica que t2 este dentro del intervalo y sea la mas cercana
        if (t_min <= t2 && t2 <= t_max && t2 < closest_t) {
            closest_t = t2;
            closest_sphere = &sphere;
            closest_triangle = nullptr;
        }
    }

    // Recorre todos los triangulos
    for (Triangle& triangle : triangles) {

        double t = IntersectRayTriangle(O, D, triangle);

        //selecciona triangulos si su interseccion es mas cercana
        if (t_min <= t && t <= t_max && t < closest_t) {
            closest_t = t;
            closest_triangle = &triangle;
            closest_sphere = nullptr;
        }
    }

    //devuelve el objeto visible mas cercano al origen del rayo
    return {closest_sphere, closest_triangle, closest_t};
}


// REFLEXION DEL RAYO

// Calcula la direccion reflejada respecto a una normal unitaria
// se usa para brillo especular y reflejos recursivos
Vector3 ReflectRay(Vector3 R, Vector3 N) {
    return subtract(multiply(N, 2 * dot(N, R)), R);
}


// ILUMINACION Y SOMBRAS

// Calcula la intensidad luminosa en un punto de la superficie
// P = punto de interseccion
// N = normal unitaria de la superficie
// V = direccion hacia el observador
// s = exponente especular

double Lighting(Vector3 P, Vector3 N, Vector3 V, int s) {

    double i = 0.0; //intensidad

    //recore fuentes de luz
    for (Light light : lights) {

        if (light.type == "ambient") {
            i += light.intensity;

        } else {

            Vector3 L; // vector desde el punto hacia la luz
            double t_max; //limite del rayo de sombra

            if (light.type == "point") {
                L = subtract(light.position, P); //direccion hacia luz puntual
                t_max = 1.0;

            } else {
                L = light.direction; 
                t_max = inf;
            }

            // Shadow
            // Lanza un rayo secundario hacia la luz para detectar obstaculos
            // 0.001 evita autointersecciones por errores de precision
            ClosestResult shadow = ClosestIntersection(P, L, 0.001, t_max, true);

            // si el objeto bloquea la luz no se suma
            if (shadow.sphere != nullptr || shadow.triangle != nullptr) {
                continue;
            }

            // iluminacion difusa
            double n_dot_l = dot(N, L);

            //solo ilumina si la luz llega por el lado frontal de la superficie
            if (n_dot_l > 0) {
                i += light.intensity * n_dot_l / (length(N) * length(L));
            }

            // Specular
            if (s != -1) {

                Vector3 R = ReflectRay(L, N);
                //compara reflexion con la direccion hacia el observador
                double r_dot_v = dot(R, V);

                //controla concentracion de brillo mientras mas alto mas brillos pequenos
                if (r_dot_v > 0) {
                    i += light.intensity * pow(r_dot_v / (length(R) * length(V)), s);
                }
            }
        }
    }

    return i;
}


// =====================================================================
// FUNCIONES DE LA BURBUJA
// =====================================================================

Color TraceRay(Vector3 O, Vector3 D, double t_min, double t_max, int recursion_depth);

const double ciclos_iridiscencia = 2.0;

// paleta iridiscente 
// Entrada: f en [0,1] (0 = se mira de frente, 1 = se mira rasante, en el borde).
// Salida: color RGB interpolado linealmente en una paleta CICLICA de 4 colores:
//   azul -> violeta -> rosa -> verde -> azul -> ...
// Interpolacion lineal entre dos colores A y B:  C = A + u*(B - A),  u en [0,1].
Color ColorIridiscente(double f) {

    const Color paleta[4] = {
        { 40,  90, 255},   // azul
        {150,  60, 230},   // violeta
        {255,  90, 180},   // rosa
        { 60, 230, 140}    // verde
    };

    f = clamp(f, 0.0, 1.0);

    // Posicion dentro de la paleta: s en [0,4) por cada vuelta.
    // fmod deja solo la parte de la vuelta actual (ciclo).
    double s = fmod(f * ciclos_iridiscencia, 1.0) * 4.0;
    int i = min(int(s), 3);   // tramo 0..3
    double u = s - i;         // posicion dentro del tramo, en [0,1]

    Color A = paleta[i];
    Color B = paleta[(i + 1) % 4];   // % 4: despues del verde vuelve al azul
    return {
        int(A.r + u * (B.r - A.r)),
        int(A.g + u * (B.g - A.g)),
        int(A.b + u * (B.b - A.b))
    };
}


//   C = alpha*Cb + (1-alpha)*Cd
//   alpha = opacidad de la burbuja en [0,1]
//   Cb    = color propio de la superficie de la burbuja
//   Cd    = color de lo que hay DETRAS 
Color MezclarAlpha(double alpha, Color Cb, Color Cd) {
    alpha = clamp(alpha, 0.0, 1.0);
    return {
        clamp(int(alpha * Cb.r + (1 - alpha) * Cd.r), 0, 255),
        clamp(int(alpha * Cb.g + (1 - alpha) * Cd.g), 0, 255),
        clamp(int(alpha * Cb.b + (1 - alpha) * Cd.b), 0, 255)
    };
}


// color visible cuando el rayo O + tD choca PRIMERO con la burbuja.
// Entradas:
//   O, D   = rayo actual;  t_max = limite superior del rayo
//   P, N   = punto de interseccion (P = O + tD) y normal unitaria en P
//   sphere = la burbuja;   recursion_depth = rebotes de reflexion restantes
//   1) factor angular f a partir de dot(N, V)
//   2) color propio Cb = (iridiscente o plano) * iluminacion difusa+ambiental
//   3) color detras Cd: el MISMO rayo, continuado despues de salir de la burbuja
//   4) mezcla alfa
//   5) brillo especular sumado encima
Color ColorBurbuja(Vector3 O, Vector3 D, double t_max, Vector3 P, Vector3 N,
                   Sphere* sphere, int recursion_depth) {

    // V = direccion desde P hacia el observador (origen del rayo) = -D, unitaria.
    Vector3 V = multiply(D, -1);
    V = divide(V, length(V));

    // FACTOR ANGULAR
    // dot(N,V) = cos(theta), theta = angulo entre la normal y la vista.
    //   centro de la burbuja (se mira de frente): cos ~ 1  ->  f ~ 0
    //   borde (se mira rasante):                  cos ~ 0  ->  f ~ 1
    // Depende solo de la geometria (N y V), no de la posicion del pixel.
    double cos_theta = clamp(dot(N, V), 0.0, 1.0);
    double f = 1.0 - cos_theta;

    // solo depuracion, modo factor_f: muestra f en gris
    // negro = se mira de frente, blanco = borde para verificar el angulo.
    if (sphere->iridiscente == 2) {
        int g = int(255 * f);
        return {g, g, g};
    }

    // ---- 2) COLOR PROPIO DE LA SUPERFICIE ----------------------------
    Color base = sphere->iridiscente ? ColorIridiscente(f) : sphere->color;

    // Lighting con s = -1 devuelve SOLO ambiental + difusa (sin especular).
    // Se reutiliza Lighting tal como viene de clase (p.64 / p.76-77).
    double i_difusa = Lighting(P, N, V, -1);
    Color Cb = {
        clamp(int(base.r * i_difusa), 0, 255),
        clamp(int(base.g * i_difusa), 0, 255),
        clamp(int(base.b * i_difusa), 0, 255)
    };

    // ---- 3) COLOR DETRAS ---------------------------------------------
    // IntersectRaySphere da las dos raices del MISMO rayo con la burbuja:
    // la menor es la entrada (cara frontal) y la mayor la salida (cara trasera).
    // Se vuelve a trazar el MISMO rayo (mismo O y D) pero con
    //   t_min = t_salida + 0.001
    // asi:
    //   - se encuentra el objeto REAL que hay detras (o el fondo si no hay nada);
    //   - la cara trasera de la burbuja se salta: la pelicula se cuenta como UNA
    //     sola capa con opacidad alpha, y no se opaca dos veces;
    //   - 0.001 es el epsilon de clase (p.77, p.86) contra autointersecciones;
    //   - t_max = el mismo que el rayo original, para no ir mas alla de la escena.
    // Si alpha >= 1 la burbuja es opaca y no hace falta trazar lo de detras.
    Color Cd = background_color;
    if (sphere->alpha < 1.0) {
        Intersection raices = IntersectRaySphere(O, D, *sphere);
        double t_salida = max(raices.t1, raices.t2);
        Cd = TraceRay(O, D, t_salida + 0.001, t_max, recursion_depth);
    }

    // ---- 4) MEZCLA ALFA ----------------------------------------------
    Color C = MezclarAlpha(sphere->alpha, Cb, Cd);

    // ---- 5) BRILLO ESPECULAR -----------------------------------------
    // Termino especular de Phong ya calculado por Lighting (p.64):
    //   especular = Lighting(s) - Lighting(-1)
    // Se SUMA como luz blanca encima de la mezcla, sin multiplicarlo por alpha:
    // en una burbuja real el reflejo de la luz se ve nitido aunque la pelicula
    // sea casi invisible. Se usa en lugar de reflejos recursivos porque es
    // local (barato), controlable y es el efecto pedido.
    if (sphere->brillo > 0) {
        double i_especular = Lighting(P, N, V, sphere->specular) - i_difusa;
        int extra = int(255 * sphere->brillo * i_especular);
        C = {
            clamp(C.r + extra, 0, 255),
            clamp(C.g + extra, 0, 255),
            clamp(C.b + extra, 0, 255)
        };
    }

    return C;
}


// TRACE RAY CON REFLEXIONES

// Traza un rayo y devuelve el color visible en su direccion
// Combina intersecciones, iluminacion, sombras y reflejos recursivos

Color TraceRay(Vector3 O, Vector3 D, double t_min, double t_max, int recursion_depth) {

    // Encuentra el objeto mas cercano que intersecta el rayo
    ClosestResult result = ClosestIntersection(O, D, t_min, t_max);

    // Si no intersecta ningun objeto, devuelve el fondo negro
    if (result.sphere == nullptr && result.triangle == nullptr) {
        return background_color;
    }

    double closest_t = result.t;

    //calcula interseccion
    Vector3 P = add(O, multiply(D, closest_t));

    Vector3 N;   //normal de superficie
    Color color; 
    int s;       //especular
    double r;    //reflectividad

    // Si el objeto intersectado es una esfera
    if (result.sphere != nullptr) {

         // Normal de la esfera: vector desde su centro hasta P
        N = subtract(P, result.sphere->center);

        // Normaliza la normal para que tenga magnitud 1
        N = divide(N, length(N));

        // Si la esfera visible mas cercana es la burbuja, su color
        // se calcula con ColorBurbuja (transparencia + color angular + brillo).
        // Las demas esferas siguen el camino original sin cambios.
        if (result.sphere->es_burbuja) {
            return ColorBurbuja(O, D, t_max, P, N, result.sphere, recursion_depth);
        }

        // Obtiene las propiedades del material
        color = result.sphere->color;
        s = result.sphere->specular;
        r = result.sphere->reflective;

    } else {

        // Calcula dos lados del triangulo
        Vector3 edge1 = subtract(result.triangle->v1, result.triangle->v0);
        Vector3 edge2 = subtract(result.triangle->v2, result.triangle->v0);

        // Producto cruz para obtener una normal perpendicular al triangulo
        N = cross(edge1, edge2);
        
        // Convierte la normal en un vector unitario
        N = divide(N, length(N));

        // Invierte la normal si apunta en la misma direccion que el rayo 
        if (dot(N, D) > 0) {
            N = multiply(N, -1);
        }

        // Obtiene las propiedades del triangulo
        color = result.triangle->color;
        s = result.triangle->specular;
        r = result.triangle->reflective;
    }

   // Calcula iluminacion ambiental, difusa, especular y sombras
    // -D apunta desde el punto de interseccion hacia el origen del rayo
    double lighting = Lighting(P, N, multiply(D, -1), s);

    // Multiplica el color base por la intensidad luminosa
    Color local_color = {
        clamp(int(color.r * lighting), 0, 255),
        clamp(int(color.g * lighting), 0, 255),
        clamp(int(color.b * lighting), 0, 255)
    };

    // Condicion base: termina si no quedan rebotes o no hay reflectividad
    if (recursion_depth <= 0 || r <= 0) {
        return local_color;
    }

    // Calcula la direccion del rayo reflejado
    Vector3 R = ReflectRay(multiply(D, -1), N);

    // Lanza un rayo secundario desde P en la direccion reflejada
    // Reduce recursion_depth para limitar los rebotes
    Color reflected_color = TraceRay(
        P, R, 0.001, inf, recursion_depth - 1
    );

    // Combina color local y reflejado:
    // color_final = (1-r)*color_local + r*color_reflejado
    return {
        clamp(int(local_color.r * (1 - r) + reflected_color.r * r), 0, 255),
        clamp(int(local_color.g * (1 - r) + reflected_color.g * r), 0, 255),
        clamp(int(local_color.b * (1 - r) + reflected_color.b * r), 0, 255)
    };
}


// IMAGEN (REUTILIZADA DEL RASTERIZADOR DE CLASE)
.
// Guarda los pixeles en memoria (framebuffer) en lugar de dibujarlos con SetPixel.
// Unica adaptacion: usa la Color del raytracer (int r,g,b) en vez de uint8_t;
// los valores ya llegan recortados a [0,255] por TraceRay.
struct Image {
    int W, H;            // Ancho y alto.
    vector<Color> pix;   // Lista de colores de pixeles (fila por fila).

    // Constructor: crea una imagen con un color de fondo.
    Image(int w, int h, Color bg) : W(w), H(h), pix(w * h, bg) {}

    // Coloca un pixel en coordenadas de pantalla (origen arriba-izquierda).
    void PutPixelScreen(int sx, int sy, Color c) {
        if (0 <= sx && sx < W && 0 <= sy && sy < H) {
            pix[sy * W + sx] = c;   // sy*W = inicio de la fila, + sx = columna
        }
    }

    // Convierte coordenadas de canvas (origen en el centro, Y hacia arriba)
    // a pantalla: sx = x + W/2, sy = H/2 - 1 - y. Es la misma conversion
    // que hacia el PutPixel original con SetPixel.
    void PutPixelCanvas(int x, int y, Color c) {
        PutPixelScreen(x + W / 2, H / 2 - 1 - y, c);
    }

    // Guarda la imagen como PPM de texto (formato P3).
    bool SavePPMP3(const string& path) const {
        ofstream f(path);
        if (!f) return false;
        f << "P3\n" << W << " " << H << "\n255\n";
        for (const Color& p : pix) {
            f << p.r << " " << p.g << " " << p.b << "\n";
        }
        return (bool)f;
    }
};


// PUT PIXEL

void PutPixel(Image& canvas, int x, int y, Color color) {
    canvas.PutPixelCanvas(x, y, color);
}


// MAIN

// Configura la escena segun el modo. Todos los modos usan la misma
// camara, luces, objetos y resolucion; solo cambian los interruptores de la
// burbuja (asi cada imagen aisla un efecto).
// Devuelve false si el modo no existe.
bool ConfigurarModo(const string& modo) {

    // Valores por defecto de la burbuja para los modos que la usan
    burbuja.alpha = 0.4;   // misma opacidad en todos los modos comparados
    burbuja.iridiscente = 0;
    burbuja.brillo = 0.0;

    if (modo == "base") {
        return true;   // escena original, sin burbuja
    } else if (modo == "opaco") {
        burbuja.alpha = 1.0;                              // tapa lo de detras
    } else if (modo == "transparente") {
        // solo transparencia: color plano, sin brillo extra
    } else if (modo == "angular") {
        burbuja.iridiscente = 1;                          // + color angular
    } else if (modo == "especular") {
        burbuja.brillo = 1.0;                             // + brillo especular
    } else if (modo == "final" || modo == "final_blanco" || modo == "desplazada") {
        burbuja.iridiscente = 1;
        burbuja.brillo = 1.0;
        if (modo == "final_blanco") background_color = {255, 255, 255};
        if (modo == "desplazada")   burbuja.center = {0.2, 0.9, 3.0}; // delante del triangulo
    } else if (modo == "factor_f") {
        burbuja.alpha = 1.0;
        burbuja.iridiscente = 2;                          // depuracion: f en gris
    } else {
        return false;
    }

    spheres.push_back(burbuja);
    return true;
}


#ifndef PRUEBAS_SIN_MAIN   // NUEVO: pruebas.cpp incluye este archivo sin su main

// WINDOWS

// La imagen ya calculada, en el formato de pixel de Windows (0x00RRGGBB).
vector<unsigned int> pixeles_ventana;
int ancho_ventana = 0;
int alto_ventana = 0;

// Procesa los mensajes de la ventana y
// repinta la imagen completa cuando Windows lo pide
LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {

    if (message == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC canvas = BeginPaint(window, &ps);

        // Describe la imagen: 32 bits por pixel, altura negativa = la fila 0
        // es la de ARRIBA, igual que en Image (sy = 0 arriba).
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = ancho_ventana;
        info.bmiHeader.biHeight = -alto_ventana;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;

        StretchDIBits(canvas,
                      0, 0, ancho_ventana, alto_ventana,   // destino en la ventana
                      0, 0, ancho_ventana, alto_ventana,   // origen en la imagen
                      pixeles_ventana.data(), &info, DIB_RGB_COLORS, SRCCOPY);

        EndPaint(window, &ps);
        return 0;
    }

    // Cierra la ventana cuando el usuario lo solicita
    if (message == WM_CLOSE) {
        DestroyWindow(window);
        return 0;
    }

    // Finaliza el programa cuando se destruye la ventana
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    // Deja que Windows maneje los mensajes restantes
    return DefWindowProc(window, message, wParam, lParam);
}


// Abre una ventana del tamano del canvas y muestra la imagen.
// Usa los mismos pasos del main original: registrar la clase, ajustar el
// tamano con AdjustWindowRect, crear, mostrar y atender mensajes hasta cerrar.
void MostrarVentana(const Image& canvas, const string& titulo) {

    // Convierte cada Color (r,g,b) al entero 0x00RRGGBB que espera Windows.
    ancho_ventana = canvas.W;
    alto_ventana = canvas.H;
    pixeles_ventana.resize(canvas.pix.size());
    for (size_t i = 0; i < canvas.pix.size(); i++) {
        const Color& c = canvas.pix[i];
        pixeles_ventana[i] = (unsigned(c.r) << 16) | (unsigned(c.g) << 8) | unsigned(c.b);
    }

    // Obtiene la instancia actual del programa
    HINSTANCE instance = GetModuleHandle(NULL);

    // Configura y registra la clase de ventana
    WNDCLASSA wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = "RayTracingWindow";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    if (!RegisterClassA(&wc)) {
        cout << "Error registering window class" << endl;
        return;
    }

    // Ajusta el tamano de la ventana para que el AREA DE DIBUJO mida W x H
    RECT rect = {0, 0, canvas.W, canvas.H};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    HWND canvas_window = CreateWindowExA(
        0, wc.lpszClassName, titulo.c_str(), WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        NULL, NULL, instance, NULL
    );
    if (canvas_window == NULL) {
        cout << "Error creating window" << endl;
        return;
    }

    ShowWindow(canvas_window, SW_SHOW);
    UpdateWindow(canvas_window);
    cout << "Ventana abierta. Cierrala para terminar." << endl;

    // Mantiene la ventana activa y procesa sus eventos
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

int main(int argc, char* argv[]) {

    // Separa la opcion --ventana del resto de argumentos
    bool mostrar_ventana = false;
    vector<string> args;
    for (int i = 1; i < argc; i++) {
        string a = argv[i];
        if (a == "--ventana") {
            mostrar_ventana = true;
        } else {
            args.push_back(a);
        }
    }

    // Sin argumentos: modo de presentacion (final + ventana)
    if (argc == 1) {
        args.push_back("final");
        mostrar_ventana = true;
    }

    if (args.empty()) {
        cerr << "Uso: " << argv[0]
             << " <modo> [tamano] [salida.ppm] [repeticiones] [alpha] [--ventana]\n"
             << "modos: base opaco transparente angular especular final"
             << " final_blanco desplazada factor_f\n";
        return 1;
    }

    string modo = args[0];
    if (args.size() >= 2) { Cw = Ch = atoi(args[1].c_str()); }
    string salida = (args.size() >= 3) ? args[2] : modo + ".ppm";
    int repeticiones = (args.size() >= 4) ? atoi(args[3].c_str()) : 1;

    if (!ConfigurarModo(modo)) {
        cerr << "Modo desconocido: " << modo << "\n";
        return 1;
    }
    if (args.size() >= 5 && modo != "base") {
        spheres.back().alpha = clamp(atof(args[4].c_str()), 0.0, 1.0);
    }
    if (Cw <= 0 || repeticiones <= 0) {
        cerr << "Tamano y repeticiones deben ser positivos\n";
        return 1;
    }

    // Posicion de la camara en el origen del espacio 3D
    Vector3 O = {0, 0, 0};

    Image canvas(Cw, Ch, background_color);

    for (int rep = 1; rep <= repeticiones; rep++) {

        // FASE CRONOMETRADA: solo el calculo de los pixeles (igual que el original).
        auto inicio = chrono::steady_clock::now();

        for (int x = -Cw / 2; x < Cw / 2; x++) {
            for (int y = -Ch / 2; y < Ch / 2; y++) {
                Vector3 D = CanvasToViewport(x, y);    // rayo primario del pixel
                D = RotateCameraRay(D);                // rotacion de camara (yaw=20)
                Color color = TraceRay(O, D, 1, inf, recursion_depth);
                PutPixel(canvas, x, y, color);
            }
        }

        auto fin = chrono::steady_clock::now();
        double ms = chrono::duration<double, milli>(fin - inicio).count();
        cout << "TIEMPO_MS,burbuja," << modo << "," << Cw << "," << rep << "," << ms << endl;
    }

    // Escritura a disco FUERA de la fase cronometrada
    if (!canvas.SavePPMP3(salida)) {
        cerr << "No se pudo guardar: " << salida << "\n";
        return 1;
    }
    cout << "Imagen guardada en: " << salida << endl;

    // La ventana se abre DESPUES de cronometrar y guardar: no afecta los tiempos.
    if (mostrar_ventana) {
        MostrarVentana(canvas, "Burbuja - modo " + modo);
    }
    return 0;
}
#endif