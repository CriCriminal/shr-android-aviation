<!-- // AVIATION: Guía del prototipo Android. -->
# Aviation en Android

Este fork incorpora el modelo de vuelo de Aviation al port PAL de Carlox33. El helicóptero rojo se puede pilotar en el nivel 1. La tienda y las misiones de ejemplo son opcionales y quedan fuera de esta versión.

## Instalación

Guarda las partidas y los datos en un lugar independiente antes de desinstalar. Las APK de prueba de Actions pueden llevar firmas distintas entre compilaciones. Si Android rechaza la actualización por la firma, verifica el respaldo antes de quitar la versión anterior.

Cierra el juego. Usa la carpeta activa de los datos PAL, normalmente una de estas dos.

- Almacenamiento compartido `/storage/emulated/0/c4rloxSimpsons`
- Almacenamiento de la aplicación `/storage/emulated/0/Android/data/com.c4rlox.simpsons/files`

Copia el **contenido** de `CustomFiles` allí. Combina las carpetas conservando los archivos que ya existan. Respeta las mayúsculas.

```text
art/cars/redheli.p3d
scripts/cars/redheli.con
aviation/audio/cHeli_EngineStart.wav
aviation/audio/cHeli_EngineStop.wav
aviation/audio/cHeli_LowRPM.wav
aviation/audio/cHeli_HighRPM.wav
```

Los dos primeros proceden de `package/Red Helicopter/CustomFiles` de Aviation. Los WAV proceden de `assets/audio`. Quien tenga los dos archivos de la versión anterior puede copiar solo la carpeta `aviation`. Si falta algún WAV o tiene un formato incompatible, el vuelo funciona sin audio de rotores.

## Primer vuelo

1. Reinicia y busca el coche especial de la Casa Dorada en el nivel 1, sin otros trucos de coche activos. El helicóptero puede aparecer hasta 13 metros alrededor de su punto habitual. Para recuperar el coche cohete, renombra temporalmente `redheli.con` con el juego cerrado y reinicia.
2. Sube y espera unos cinco segundos. Despega en vertical y deja atrás el muro antes de inclinarte hacia delante. Suelta el ascenso para estabilizarte.
3. Gira y suelta el control de cámara. La vista de seguimiento debería regresar detrás de la cola. Mantén el ascenso para probar el techo suave a 90 m sobre el despegue. Por encima de 4,5 m sobre el suelo se omiten las barreras 2D del port. Los obstáculos con volumen siguen activos.
4. Desciende sobre suelo llano. Espera a que se estabilice antes de salir. Las palas tardan unos cuatro segundos en detenerse. El daño se ha reducido un 99 %. Un choque rápido con poca vida todavía puede romper un rotor. La llave inglesa lo repara.

## Pantalla táctil

| Acción | Control |
|---|---|
| Avanzar o retroceder | Joystick izquierdo arriba o abajo |
| Inclinarse a un lado | Joystick izquierdo a izquierda o derecha |
| Girar la nariz | Flechas horizontales de la derecha |
| Subir o bajar | Flechas verticales de la derecha |
| Mirar alrededor | Arrastrar en una zona libre a la derecha del joystick |
| Alternar la vista | Icono de cámara |

En el editor de controles táctiles pasa por personaje, vehículo y menú. Pulsa **3/3** para abrir la página adicional de vuelo. Arrastra para mover, toca para cambiar el tamaño y pulsa la marca de verificación para guardar y salir. RESET afecta solo a la página actual. Comprueba los cambios tras reiniciar.

## Mando físico

El HUD táctil se oculta al activar el mando. El stick izquierdo inclina el helicóptero, el derecho mueve la cámara. R2/RT sube y L2/LT baja. L1/LB y R1/RB giran la nariz. Los coches conservan sus funciones habituales. Desconecta el mando para volver al perfil táctil.

## Prueba del audio

Escucha el arranque, el bucle al ralentí, el cambio de revoluciones al despegar y la parada al bajar. Cambia el volumen de efectos. Prueba el menú de pausa y minimiza la app durante diez segundos. Al volver comprueba que no haya saltos de sonido ni controles pulsados.

## Créditos y condiciones

- [YoriRitsuko y colaboradores de Aviation](https://github.com/YoriRitsuko/Aviation). Código y scripts bajo [licencia MIT](../../code/aviation/LICENSE-Aviation-MIT.txt). El modelo de YoriRitsuko, las texturas y el audio conservan sus [condiciones originales](https://github.com/YoriRitsuko/Aviation/blob/main/ASSETS.md).
- [Carlox33 y colaboradores del port Android](https://github.com/Carlox33/The-Simpsons-Hit-and-Run-Android). La revisión usada no incluye una licencia general en la raíz. Se mantienen los avisos originales del port y sus dependencias.
- Los archivos del juego pertenecen a sus respectivos titulares. La APK y el repositorio de integración no incluyen los datos PAL ni los recursos del helicóptero.

<!-- // AVIATION: Prueba del trayecto y las carreras. -->
## Trayecto a la casa de Homero

Vuela en línea recta desde la Casa Dorada sobre las colinas. Comprueba que aparecen las calles y edificios del barrio. Si el suelo todavía no está cargado, la ayuda de vuelo detiene el descenso. Espera sobre la calle y vuelve a bajar cuando aparezca el terreno. Aterriza despacio, suelta los controles y pulsa salir. Habla con un personaje y vuelve al helicóptero. Prueba una carrera que admita el vehículo actual y sobrevuela los puntos de control en orden. Las misiones que imponen un vehículo mantienen esa condición.
