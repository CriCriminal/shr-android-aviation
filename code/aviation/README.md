# Aviation para Android

Las cuatro cabeceras de este directorio y las pruebas de `tests/aviation/` proceden
de [Aviation, revisión aa971f1c](https://github.com/YoriRitsuko/Aviation/tree/aa971f1c5e3e51946eaaf7bf88f54edc5eed731c).
Copyright (c) 2026 YoriRitsuko and Aviation contributors.
Se conserva la [licencia MIT](LICENSE-Aviation-MIT.txt) del código. Los modelos,
las texturas y el audio tienen [condiciones propias](https://github.com/YoriRitsuko/Aviation/blob/aa971f1c5e3e51946eaaf7bf88f54edc5eed731c/ASSETS.md)
y quedan fuera de esta integración.

En la fase 1, el NDK compila las cabeceras junto con la biblioteca nativa del
port de Carlox33. Las funciones son en línea. La conexión con el vehículo y
los controles de juego corresponde a la fase 2.

## Pruebas en PC

Desde la raíz del repositorio, con un compilador C++17 y una terminal Bash
o Git Bash, ejecutar ambos programas. Cada uno devuelve cero si pasa.

```sh
mkdir -p build/aviation
g++ -std=c++17 -Icode/aviation tests/aviation/flight_model.cpp -o build/aviation/flight_model && ./build/aviation/flight_model
g++ -std=c++17 -Icode/aviation tests/aviation/damage_model.cpp -o build/aviation/damage_model && ./build/aviation/damage_model
```

También se puede usar `clang++`. La prueba de vuelo termina en silencio si pasa.
