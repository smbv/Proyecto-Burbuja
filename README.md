# Proyecto Burbuja - COMP 4046

Simulacion de una burbuja semitransparente con efecto iridiscente mediante raytracing en C++.

## Caracteristicas
- Transparencia mediante composicion alfa
- Iridiscencia mediante interpolacion RGB
- Iluminacion ambiental, difusa y especular
- Sombras y reflejos
- Generacion de imagenes PPM

## Requisitos
- Windows
- g++ con soporte para C++17 (MSYS2/MinGW)
- Biblioteca GDI32 de Windows

## Compilacion
g++ -std=c++17 burbuja.cpp -o burbuja.exe -lgdi32

## Ejecucion
.\burbuja.exe

## Generar imagen final
.\burbuja.exe final 500 final.ppm 1 0.4 --ventana
