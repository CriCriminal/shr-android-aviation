<!-- // AVIATION: Comprobaciones previas a la integración nativa. -->
# Aviation · Fase 0

Port [Carlox33, 2dca8ce7](https://github.com/Carlox33/The-Simpsons-Hit-and-Run-Android/tree/2dca8ce71e030413074d728a1df8bc0501ccbd45).
Referencia de solo lectura [YoriRitsuko, aa971f1c](https://github.com/YoriRitsuko/Aviation/tree/aa971f1c5e3e51946eaaf7bf88f54edc5eed731c).
Las rutas con prefijo `Aviation/` pertenecen a esa referencia. Los números de línea corresponden a estas revisiones.
El aviso de `Aviation/LICENSE:1–21` se conserva íntegro en el original y debe acompañar al código al incorporarlo. `Aviation/ASSETS.md:3` separa los modelos, texturas, sonidos y capturas del código MIT.

## 1. Compilación base y arranque

El proyecto Gradle está en `android-project/`. Su `build.gradle:9` usa AGP 8.7.3 y `gradle/wrapper/gradle-wrapper.properties:3` selecciona Gradle 8.12. Usar JDK 17. En `app/build.gradle:7–24,43–69,93` figuran SDK 35, mínimo 24, NDK 28.2.13676358, CMake 4.1.2, PAL, ARMv7 y ARM64 y FFmpeg 6.0 por Prefab. `code/CMakeLists.txt:553–555` genera libmain.so.

Hay tres variantes, `debug`, `release` y `releaseWithLogs`. La última hereda de release y habilita depuración, pero no fija firma ni define por sí sola RAD_DEBUG. Para la primera prueba usar `:app:assembleDebug` y comprobar el modo nativo. Conviene compilar en Windows por diferencias de mayúsculas como `code/worldsim/skidmarks/allskidmarks.cpp` (SkidMarkmanager.cpp frente a skidmarkmanager.cpp).

El intento local se detuvo antes de Gradle por falta de Java. La [primera ejecución](https://github.com/CriCriminal/shr-android-aviation/actions/runs/49160057149) falló en checkDebugAarMetadata por falta de FFmpeg 6.0. El repositorio de [leleliu008](https://github.com/leleliu008/ndk-pkg-prefab-aar-maven-repo/releases/tag/2023.08.14.00.12) indicado por Carlox33 contiene el AAR y el POM exactos. Se comprobó el SHA-256 y la carpeta superior que debe omitirse al extraer en mavenLocal (android-project/build.gradle:19–24).

Pendiente validar el APK en Android con datos propios de PC (ver `INSTALLATION.md:15–45`). Conservar una copia de datos y partidas antes de cambiar de firma. El paquete sigue siendo `com.c4rlox.simpsons`. Las claves de prueba de Actions son temporales y pueden cambiar entre ejecuciones.

Para probar, descomprimir el artefacto y usar `adb install app-debug.apk` en una instalación limpia. Abrir una vez y copiar los datos PAL propios a la carpeta creada por la app. En `android-project/app/src/main/java/com/c4rlox/simpsons/`, `SimpsonsActivity.java:207–211` y `SHARStoragePaths.java:12,38` eligen entre Android/data/com.c4rlox.simpsons/files y c4rloxSimpsons en el volumen activo. Probar inicio, selección de idioma, conducción y salida del vehículo. Registrar modelo, versión de Android, ruta y resultado.

## 2. Archivos sueltos y RCF

- `code/main/win32main.cpp:109–125,314–349` inicializa las opciones también en Android. `CMakeLists.txt:142–151` define RAD_DEBUG para Debug, RAD_RELEASE en otros modos. `code/main/commandlineoptions.cpp:69–79,142–155` activa CLO_CD_FILES_ONLY en RAD_RELEASE. CDFILES lo activa y HOSTFILES lo desactiva.
- `code/loading/cementfilehandler.cpp:89–102` elige BeforeDrive con ese indicador y AfterDrive sin él. `libs/radcore/src/radfile/common/requests.cpp:450–506` busca en ese orden, con el disco en medio. Por defecto se espera que en Debug gane el archivo suelto y en RAD_RELEASE gane una entrada homónima del RCF. Un archivo nuevo sin entrada puede cargarse en ambos. El registro de `scripts.rcf` está en `code/sound/soundrenderer/soundrenderingmanager.cpp:766`.
- `libs/radcore/src/radfile/sdl/sdldrive.cpp:408–429,599–647,1060–1067` elige la raíz, convierte barras inversas en / y conserva la caja del nombre. Usar la ortografía exacta. `code/worldsim/vehiclecentral.cpp:917–932` pide `scripts/cars/<nombre>.con` salvo que se indique otro fichero. `code/worldsim/parkedcars/parkedcarmanager.cpp:727–729` pide `art/cars/<nombre>.p3d`.
- Prueba pendiente en el teléfono. Iniciar sin cambios y conducir en el nivel 1. Guardar el original, poner una copia propia de `scripts/cars/homer_v.con` en la raíz activa, bajar temporalmente SetTopSpeedKmh a 25 y reiniciar. Comparar velocidad y `adb logcat -s SimpsonsHitAndRun:I AndroidRuntime:E` con la primera partida. Buscar la ruta y `access(R_OK)=0`. El mensaje de intento de apertura por sí solo no confirma la lectura. Restaurar la copia y verificar la velocidad normal. Si el RCF gana, evaluar una búsqueda limitada a mods antes de cambiar la prioridad global.

## 3. Gravedad

`code/worldsim/worldphysicsmanager.cpp:100,238` usa metros y gravedad Y de −1600 cm/s². `libs/sim/simcommon/simutility.cpp:103–104` da escala 0,01 y `simenvironment.cpp:144–148` aplica la conversión. El resultado es −16 m/s². Coincide en magnitud con la compensación positiva de `Aviation/src/flight_model.hpp:8–9,140`.

## 4. Tiempo

`code/worldsim/worldphysicsmanager.cpp:1164,1202–1210,1239–1243,1519` convierte milisegundos a segundos y reparte el intervalo en subpasos. `code/worldsim/vehiclecentral.cpp:1597–1608` pasa cada dt a `code/worldsim/redbrick/vehicle.cpp:2201–2222`. Pasarlo en segundos, sin volver a dividirlo. `Aviation/src/flight_model.hpp:95` ya limita a 0–0,066 s. No alterar el reloj del vehículo.

## 5. Correspondencia de Vehicle

Comparación de `Aviation/src/heli.cpp:44–71,669,699–702,719–756` con `code/worldsim/redbrick/vehicle.h`. Los offsets son del ejecutable x86. Para ARM se usarán nombres y métodos. El orden de las nueve entradas se deduce de las declaraciones y se debe validar al probar los controles.

| Offset PC | Miembro o acceso del port | Línea de vehicle.h |
|---|---|---|
| 0xa4 | mVehicleType | 105 |
| 0xb4 | mGeometryVehicle | 133 |
| 0xb8 | mTransform, filas 0/1/2/3 para derecha, arriba, frente y posición | 135–138 |
| 0xf8 | mName | 143 |
| 0x1a1 | mDrawVehicle | 291 |
| 0x1a4 | mGas | 306 |
| 0x1a8 | mLastGas | 307 |
| 0x1ac | mDeltaGas | 308 |
| 0x1b0 | mBrake | 309 |
| 0x1b4 | mWheelTurnAngle | 310 |
| 0x1b8 | mWheelTurnAngleInputValue | 311 |
| 0x1bc | mReverse | 312 |
| 0x1c0 | mEBrake | 313 |
| 0x1dc | mUnmodifiedInputWheelTurnAngle | 327 |
| 0x1f6 | mAirBorn | 389 |
| 0x264 | mUserDrivingCar / IsUserDrivingCar() | 438–439 |
| 0x2b8 | mDesignerParams.mDpMass / GetMass() | 527,663 |
| 0x2ec | mDesignerParams.mHitPoints (máximo) | 547,617 |
| 0x494 | mVehicleDestroyed / IsVehicleDestroyed() | 798–800 |
| 0x496 | mAlreadyPlayedExplosion | 803 |
| 0x4a0 | mHitPoints (actual) | 810 |
| 0x4a4 | mVehicleCanSustainDamage | 811 |
| 0x4a8 | mSimStateArticulated / GetSimState() | 349,827 |

El estabilizador se activa en vuelo en `code/worldsim/redbrick/physicslocomotion.cpp:1255–1257,1323`. La salida voluntaria usa varias transiciones en `code/ai/state.cpp:359–421`. El paso directo bajo 30 km/h permite intentar salir durante el vuelo estacionario. Distinguirlo de la salida por destrucción en las líneas 333–341.

Para la altura usar `Vehicle::GetGroundY()` (`code/worldsim/redbrick/vehicle.h:231`, `vehicle.cpp:2397–2438`). En vuelo promedia las cuatro intersecciones guardadas. `GetTerrainIntersect` en `vehicle.cpp:4108–4113` devuelve la propia posición del vehículo, lo que daría altura cero. Si falla una consulta, la caché puede quedar desactualizada (`physicslocomotion.cpp:1723–1766`). Se puede validar con `code/render/IntersectManager/IntersectManager.cpp:1249–1265` y el indicador de plano encontrado. Aviation contempla suelo desconocido en `Aviation/src/flight_model.hpp:96–104`.

## 6. Velocidades y momento angular

En `Aviation/src/heli.cpp:719–756` se escribe el estado y se sincroniza después. El equivalente funcional de 0x517b40 se puede llamar por la API pública. Rutas relativas a `libs/sim/`.

1. Usar el estado raíz activo. `simcommon/simstatearticulated.hpp:40–49,79–85` y `simcommon/simstatearticulated.cpp:694–713` distinguen raíz y articulaciones. Verificar estado, objeto y masa inversa no nula.
2. Pasar a `sim::simSimulationCtrl` y comprobar el resultado. `simcommon/simstate.cpp:240–262` sincroniza y despierta solo al cambiar de modo. Si ya estaba en simulación y dormido, considerar `WakeUp()` (simcommon/simulatedobject.hpp:43).
3. Asignar por referencia `GetLinearVelocity()` y `GetAngularVelocity()` (simcommon/simstate.hpp:82–108, equivalentes de 0x50, 0x5c, 0x6c y 0x70 para velocidades, control y objeto).
4. Llamar después a `state->GetSimulatedObject()->SyncSimObj(false)`. El método de SimState es protegido (simcommon/simstate.hpp:136–145) y delega exactamente así (simcommon/simstate.cpp:326–330). La interfaz pública usa true por defecto (simcommon/simulatedobject.hpp:29). Omitir false borraría las velocidades. `simphysics/physicsobject.cpp:204–235,413–426` recalcula L = Iω y luego integra el par para recuperar ω. Validar en fase 2 que el siguiente subpaso conserva la orden.

## 7. C++

Ni `CMakeLists.txt:126–155` ni el objetivo de `code/CMakeLists.txt:553–578` fijan CMAKE_CXX_STANDARD. Java 11 en Gradle no determina el dialecto de Clang. `Aviation/src/flight_model.hpp:59,95` requiere std::clamp. Verificar __cplusplus con el compilador NDK del build. Si es inferior a 201703L, usar un clamp local en la fase 1 sin cambiar el estándar del motor.

## 8. Cámaras

`Aviation/assets/build_asset.py:34–35,247` y `Aviation/package/Red Helicopter/CustomCarSupport.ini:3` usan 97 y 353. `code/loading/cameradataloader.cpp:94–111` registra chunks FOLLOWCAM por ID. `code/camera/followcam.h:89–92` y `followcam.cpp:73,516–539` buscan GetID() + 256 × tipo (cerca 0, lejos 1). `code/camera/supercamcentral.cpp:2384–2395` devuelve NULL si falta. En ese caso SetTarget emite un aviso y conserva los parámetros anteriores o iniciales.

`code/worldsim/redbrick/vehicle.cpp:3945–3947` devuelve mVehicleID. `vehicleinit.cpp:97,817–1264` parte de INVALID y no reconoce redheli. `code/constants/vehicleenum.h:163–167` termina en REDBRICK, NUM_VEHICLES e INVALID. Los chunks solos no solucionan la asociación. Resolver el ID de cámara para redheli sin usar 97 como índice general de vehículos.

Verificación del fichero local `Aviation/package/Red Helicopter/CustomFiles/art/cars/redheli.p3d` en lectura. Se recorrieron 421 chunks respetando sus longitudes. Los dos de tipo 0x03000100 (`code/constants/srrchunks.h:34`) comienzan en los bytes 142023 y 142063, con IDs 97 y 353. El archivo contiene los nombres mainRotor, tailRotor, aviationMainTip y aviationTailTip. Queda por comprobar la carga en Android.

## 9. Truco de aparición

La búsqueda de CHEAT_ID_RC_CAR en code da tres sitios. En `code/cheats/cheats.h:28–78` se declara el ID, en `code/cheats/cheats.cpp:118–122,273` se registra una secuencia de cuatro entradas y en `code/worldsim/parkedcars/parkedcarmanager.cpp:695–729` AddFreeCar selecciona dune_v y solicita el modelo. Para redheli habrá que usar una secuencia libre, respetar la prioridad de la cadena y documentar los mandos en `CHEATS.md:290,641,990,1340`. Revisar el límite de 32 bits y los desplazamientos de `code/cheats/cheatinputsystem.cpp:311–315,342` antes de añadir un ID.

El recuento del enum, incluidos sus dos alias, da 32 valores activos (0–31). El siguiente ID sería 32, fuera de CHEATBITMASK. Para la fase 2, ampliar la máscara y usar un operando del mismo ancho en los tres desplazamientos. Revisar también DisableAllCheats (`code/cheats/cheatinputsystem.cpp:359–374`) y la paginación de `code/presentation/gui/frontend/guiscreenoptions.cpp:246,557`. No se cambió el registro de trucos en esta fase.

<!-- // AVIATION: Lectura previa de la fase 1. -->
## Fase 1 · Biblioteca de vuelo

Base de trabajo `feature/aviation-f0` en `0b4b6682`. Los APK de la fase 0 se compilaron en [Debug](https://github.com/CriCriminal/shr-android-aviation/actions/runs/49161641391) y [ReleaseWithLogs](https://github.com/CriCriminal/shr-android-aviation/actions/runs/49161849214). Siguen sin confirmarse el arranque en el teléfono y la prioridad de los archivos sueltos.

- En Aviation `aa971f1c`, `src/flight_model.hpp:1–9,40–72,85–104` usa solo la biblioteca estándar y define el modelo, los rotores y el paso de simulación en segundos. `src/damage_model.hpp`, `src/chase_camera.hpp` y `src/mission_flight.hpp` incluyen esa cabecera y definen funciones en línea. Se pueden copiar sin cambiar la física, junto con `LICENSE`. Los hooks x86, el audio de Windows y los recursos quedan fuera.
- `tests/flight_model.cpp:1–2,63–271` cubre cámara, pilotaje, aterrizaje, rotura de rotores, pasos de 30 y 60 Hz y navegación. `tests/damage_model.cpp:1,15–40` comprueba daños y efectos. Cada prueba tiene su propio main. Se debe quitar el prefijo relativo `../src/` y usar `-Icode/aviation`. Los modelos usan std::clamp y la ruta de prueba deduce el tipo de std::array, lo que requiere C++17.
- En el port, `CMakeLists.txt:219` entra en code. `code/CMakeLists.txt:1,528–559` enumera archivos individuales y construye la biblioteca compartida main en Android. Un archivo de compilación con las cabeceras permite al NDK comprobarlas para ambas ABI sin registrar todavía vehículos ni modificar Vehicle::Update. La ruta de inclusión debe ser privada del objetivo Android. Los dos ejecutables de prueba se compilan aparte en el PC.

### Pruebas en PC

Clang 23.1.7 para Windows x86_64 compiló las cuatro cabeceras y `code/aviation/aviation.cpp` con C++17, `-Wall -Wextra -Werror`. Tanto `flight_model` como `damage_model` terminaron con código 0 al compilar con `-O2`. Las cabeceras y la licencia coinciden byte por byte con el original. En las pruebas solo se adaptaron los includes y se añadió la marca de Aviation. Los comandos de reproducción están en [el README de la biblioteca](../../code/aviation/README.md).

<!-- // AVIATION: Validación en teléfono y revisión previa del contador de FPS. -->
### Validación de la fase 1 en Android

[Actions #7](https://github.com/CriCriminal/shr-android-aviation/actions/runs/49168248504) compiló el APK PAL Debug de `a3ff937e` y verificó firma, ARMv7 y ARM64. El usuario confirmó que el juego funciona en su teléfono. No se ha confirmado por separado la prueba de prioridad de archivos sueltos.

El contador de RenderManager.cpp:651 está dentro de una implementación comentada. La función activa llama a RENDER_PROFILER en la línea 818. En code/debug/profiler.cpp:46–54,213,411–472, sDisplay controla la tabla verde Game Time y la recogida de muestras. Desactivarlo por defecto en Android conserva los registros de vuelo y la variante Debug.

<!-- // AVIATION: Lectura previa del prototipo volable. -->
## Fase 2 · Prototipo volable

- `Aviation/src/heli.cpp:655–756` guarda los mandos antes de limpiar nueve campos y aplica la orden después del update del motor. `code/aviation/flight_model.hpp` inicia el vuelo con colectivo positivo y lo termina tras 0,22 s de contacto estable. En esta fase se omiten rotores, audio, daños adicionales y piloto automático.
- `worldsim/redbrick/vehicle.h` expone el nombre, la matriz, los mandos y el estado. `vehicleinit.cpp:280,410–413` inicializa las banderas y copia el nombre. `vehicle.cpp:2201–2383` normaliza arriba y frente y actualiza la colisión. GetGroundY usa las ruedas o la caché del terreno. Aplicar las velocidades según el punto 6 de fase 0 con SyncSimObj(false). Liberar el estado al abandonar el vehículo o destruirlo.
- `worldsim/worldphysicsmanager.cpp:1229–1243,1519` llama a PreSubstepUpdate una vez antes del bucle de física. `vehiclecentral.cpp:1432–1562` lee los mandos y reacciona al claxon. El claxon no se guarda en Vehicle. Leer el controlador en cada subpaso para conservar la entrada y evitar el salto y el evento del claxon al descender. `humanvehiclecontroller.cpp:167–318` expone acelerador, freno, giro, freno de mano y claxon.
- `physicslocomotion.cpp:1323` corrige la inclinación. `ai/state.cpp:333–455` separa la expulsión por destrucción de la salida voluntaria. Bloquear la segunda antes del selector de estados para evitar que el frenado de salida active el colectivo.
- `cheats/cheats.h:28–78` ya usa los bits 0–31. Ampliar máscara y desplazamientos en `cheatinputsystem.cpp:311–342`. DisableAllCheats recorre la máscara y `guiscreenoptions.cpp:245–252,548–557` pagina con NUM_CHEATS. La secuencia 3,0,3,2 está libre en `cheats.cpp`. Seguir el orden de `worldsim/parkedcars/parkedcarmanager.cpp:695–729` y las equivalencias de `CHEATS.md`. El P3D y el CON de redheli se instalan localmente, fuera del repositorio.

<!-- // AVIATION: Pruebas y uso del prototipo. -->
### Pruebas de fase 2

En PC pasaron flight_model y damage_model con Clang C++17. Se verificaron 33 secuencias únicas, el bit 32 independiente del bit 0 y, con dobles locales del controlador y el cuerpo físico, el ciclo de vuelo, el bloqueo de salida, un coche normal y los 30 estados simultáneos. Estos dobles no reproducen las colisiones del port.

Para probar en Android, copiar desde el directorio CustomFiles del mod los archivos `art/cars/redheli.p3d` y `scripts/cars/redheli.con` con sus rutas relativas a la raíz de datos del juego. Reiniciar el juego y entrar al nivel 1. El helicóptero aparece en el punto del coche especial sin introducir un truco. Las combinaciones de CHEATS.md requieren mando externo.

Subir con el freno de mano, soltarlo para mantener altura, avanzar con acelerador, retroceder con freno, girar con el volante y descender con el claxon. Verificar que no se puede salir en vuelo estacionario. Tras aterrizar, esperar a que se estabilice y bajar. Comprobar también un coche normal. Consultar `adb logcat -s SimpsonsHitAndRun:I` y buscar Aviation. Pendiente la prueba en el teléfono. Sin animación de rotores ni audio de helicóptero.

<!-- // AVIATION: Revisión previa de la aparición sin mando. -->
### Fase 2 · Acceso táctil

En code/cheats/cheatinputhandler.cpp se requieren dos gatillos. Las zonas táctiles equivalentes de code/input/touch/touchhudsystem.cpp:503–510,1324–1341 solo se usan en el libro de estadísticas. Opciones carece de esa combinación. El HUD de vehículo ya incluye VehicleHandBrake y VehicleHorn.

code/loading/locatorloader.cpp:254–274 entrega el punto del coche especial a ParkedCarManager::AddFreeCar al cargar la zona. Aprovechar esa selección en el nivel 1, después de los otros trucos de vehículos. Para comprobar los dos archivos locales usar la misma raíz que libs/radcore/src/radfile/sdl/sdldrive.cpp:408–429 y code/input/touch/touchassetextractor.cpp:20–28. Conservar el vehículo original si falta un archivo.

<!-- // AVIATION: Diagnóstico previo del cierre al intentar entrar en redheli. -->
### Fase 2 · Entrada en el helicóptero

En el APK #12 el usuario vio redheli y a Barney. El juego se cerró al intentar subir. Sin registro del teléfono, se revisó la ruta anterior al control de vuelo. En code/ai/state.cpp:891–897, GetIn::Enter emite EVENT_GETINTOVEHICLE_START. code/sound/soundloader.cpp:514–524 llama a LoadCarSound. En las líneas 393–408 se exige un índice de sonido válido antes de comprobar si se debe omitir la carga. El modelo personalizado conserva VehicleEnum::INVALID (vehicleinit.cpp:98 y constants/vehicleenum.h). La tabla termina en REDBRICK. En Debug, raddebug.hpp:105,195 y raddebug/debug.cpp:149,195–218 pueden detener la aplicación ante esa aserción.

La búsqueda por nombre de los sonidos de puertas y motor tolera parámetros ausentes en soundfxgameplaylogic.cpp:1162 y vehiclesoundplayer.cpp:1673–1769. La cámara de seguimiento también admite datos ausentes. Limitar el cambio al cargador de sonidos de coches para el helicóptero, que todavía carece de sonido propio.

En PC se compiló el método LoadCarSound y la tabla original con dobles de vehículo y de carga. Antes del cambio, redheli calculaba el índice 116 para una tabla de 115 entradas y disparaba la aserción. Después, no solicita sonidos. homer_v conserva el índice 23 y un coche desconocido ajeno al mod sigue disparando la comprobación. Pasaron también las pruebas de vuelo, daño y aparición. Falta repetir la entrada en el teléfono.

<!-- // AVIATION: Revisión previa de la pausa al minimizar Android. -->
### Android · Pausa en segundo plano

SDLActivity.java:479–521 usa onStop/onStart en multiventana y onPause/onResume en los demás casos. SDL2/src/video/android/SDL_androidevents.c:110–177 emite las transiciones, suspende los dispositivos SDL y bloquea el hilo. El audio del port usa otro dispositivo en libs/radsound/src/hal/win32/system.cpp:168–190. OpenAL Soft incluye alcDevicePauseSOFT y alcDeviceResumeSOFT (alc/alc.cpp:3468–3515).

code/main/game.cpp:843–898 mide el tiempo antes de SDL_PollEvent. Al volver hay que actualizar la referencia de tiempo para evitar un salto. TouchHudSystem::ClearActiveTouches libera la dirección y los botones. Conservar la pausa manual y dejar que SDL gestione el contexto gráfico.

Prueba local con las cabeceras SDL2 y OpenAL Soft del port y eventos y dispositivo simulados. Pasaron tres ciclos de suspensión y retorno, transición duplicada, descarte de pulsaciones pendientes, reinicio del reloj, contexto de audio ausente y salida. El APK #13 solo incluye el ajuste de entrada en redheli. En el siguiente lote Android, minimizar con música y durante vuelo, esperar 10 s y volver. Comprobar silencio en segundo plano, ausencia de saltos o controles bloqueados y que se conserve una pausa manual.

<!-- // AVIATION: Lectura previa de la fase 3. -->
## Fase 3 · Rotores y daño

La aparición y Barney se confirmaron en el teléfono. Falta validar la entrada con la corrección de la fase 2. Se trabaja en una rama aparte. La fase 7 (tienda y misiones) es opcional.

- En Aviation/src/heli.cpp:71–73,421–449,705–761 se guardan rpm al cambiar de estado. El arranque dura 5,004 s y la parada 4,214 s. Mantener el estado al bajar para que termine la parada y no se reparen las palas al cambiar de piloto.
- Aviation/src/rotor_visuals.hpp y assets/build_asset.py usan dos cadenas raíz, eje y punta. libs/poser/src/pose.cpp copia los estados a tPose. En libs/pure3d/p3d/anim/pose.hpp se exponen parent, objectMatrix, worldMatrix y FindJoint. compositedrawable.hpp ofrece FindNode, IsVisible y GetDrawable. En geometryvehicle.cpp:863–886,1074–1086,1576–1586 se pueden aplicar tShaderIntBroadcast y rotación temporal alrededor de la llamada al compuesto. Restaurar las matrices y la visibilidad al salir.
- heli.cpp:463–619,625–652 y damage_model.hpp distinguen aterrizaje, colisión y rotura. IntersectionList::FillIntersectionListStatics usa IntersectManager y TestIntersectionStatics incluye vallas. Ejecutar como máximo un barrido por rotor cada 85 ms. Vehicle::PostReactToCollision calcula el impulso y distingue los cuerpos. TriggerDamage actualiza mHitPoints y la destrucción. Conservar el truco de invulnerabilidad. vehicleparticleemitter.cpp:213–215 registra eEngineSmokeLight, Medium y Heavy. GeometryVehicle::SetEngineSmoke es privado y Vehicle es su amigo.
- ai/actionbuttonhandler.cpp:3925 repara con Vehicle::ResetDamageState. Replicar RepairAircraft de heli.cpp:1056–1076 y la protección de 1,35 s. Para los restos, simcollision/collisionobject.hpp permite suspender y restaurar colisión y rayos sin escribir offsets de PC.

Pruebas locales con Clang C++17 en tests/aviation/rotors.cpp y los dos tests de fase 1. Un ensayo adicional con dobles locales de Pure3D, control, cuerpo y detección de impactos comprobó jerarquía, fundido, restauración de matriz, rotura y persistencia al bajar, protección de reparación, ocultación y restauración de colisión. Falta validación del render y las colisiones en Android.

Prueba del lote en Android. Subir a redheli, esperar algo más de cinco segundos antes de despegar y comprobar el fundido al volar. Aterrizar y bajar para ver la parada progresiva. En otra prueba, rozar un edificio con las palas y recoger una llave inglesa para verificar reparación. El perfil táctil específico, el sonido de rotor y la cámara de seguimiento corresponden a fases 4, 5 y 6.

<!-- // AVIATION: Revisión previa del despegue junto a la Casa Dorada. -->
## Fase 3 · Protección y espacio de despegue

En la #15 se puede subir pero las palas se rompen al arrancar. CreateFreeCar en parkedcarmanager.cpp usa el punto del coche y SetInitialPositionGroundOffsetAutoAdjust suma la altura de reposo. IntersectManager::FindIntersection permite buscar suelo y normal. IntersectionList::FillIntersectionListStatics incluye vallas que TestIntersectionStatics proyecta en 2D. No conviene confiar solo en subir unos metros.
CheckRotorStrikes en aviation.cpp rompe el rotor desde 0,27 rpm normalizadas sin comprobar vuelo, velocidad ni salud. El daño del casco y los golpes del vehículo pasan por Vehicle::TriggerDamage en vehicle.cpp. Reducir allí una sola vez, antes de calcular el límite de vida. Conservar el punto original si no hay suelo despejado y proteger el ascenso vertical incluso en ese caso.

Prueba local con dobles de terreno, muro y vehículo. Se conservó el origen sin suelo válido, se encontró una diagonal libre al bloquear el frente y se pudo despegar verticalmente en contacto continuo. Se comprobó el factor 0,01 y la rotura a 18 m/s con menos del 10 % de salud. Pendiente probar en la mansión real.

<!-- // AVIATION: Lectura previa de las correcciones en vuelo y la cámara de la fase 6. -->
## Vuelo confirmado en la #16 · Barreras y seguimiento

El piloto confirmó el despegue y reportó impactos en altura y cámara fija. Se adelanta la cámara por este fallo. En WorldPhysicsManager::UpdateFencePiece ambos extremos de la barrera toman callerPosition.y. WorldCollisionSolverAgentManager::PreCollisionEvent procesa las parejas y aplica a CameraSphere la corrección de posición. IntersectionList añade además vallas 2D a los rayos de los rotores y de la cámara. Excluir solo redBrickPhizFence para el helicóptero pilotado a más de 4,5 m del suelo y su cámara, conservando volúmenes 3D y suelo. GetGroundY usa la media de los cuatro contactos en vuelo.
FollowCam::Update activa UNSTABLE por IsAirborn y sustituye la varilla calculada por una fija. CalculateRod ya usa GetHeading (mVehicleFacing), el eje stickX de Android y retorno interpolado al soltarlo. SuperCamCentral calcula la lista de obstáculos con GetIntersectionRadius. Los modos cerca y lejos comparten FollowCam. Aviation/src/heli.cpp 949–1055 y chase_camera.hpp calculan la separación con la matriz de la aeronave, la lente, los dos radios y el encuadre de cola. Usar el objetivo real de la cámara y los datos del módulo en lugar de direcciones del ejecutable.

Clang C++17 pasó flight_model (incluye cámara), damage_model y rotors. Ensayo local con dobles de vehículo, cámara y barreras y el bloque real de PreCollisionEvent. A 10 m se filtró la valla en ambos órdenes, a 4 m se conservó. El coche normal y los obstáculos 3D siguieron su ruta habitual. En teléfono repetir el mismo trayecto y girar en vuelo, soltar la cámara y comprobar el retorno detrás de la cola.

<!-- // AVIATION: Revisión del techo de vuelo. -->
## Techo suave

flight_model.hpp reduce la consigna de ascenso a 7,5 m del techo situado 90 m sobre el despegue. mClimb solo puede frenar 5,15 m/s² y la velocidad real responde con retardo. A 9 m/s se necesitan al menos 7,86 m incluso sin ese retardo. El port aplica gravedad de 16 m/s² en worldphysicsmanager.cpp. tests/aviation/flight_model.cpp la resta al integrar. Verificar altura máxima, avance, giro y descenso sin usar una colisión ni corregir la posición.

Antes del ajuste se superó el techo en 2,5362 m a 20 FPS. Con la reducción progresiva en los últimos 14 m y límite de velocidad neta se mantuvo dentro de 1 mm por debajo del techo de 90 m en simulación a 20, 30, 60 y 120 FPS. Se verificó avance, giro y descenso. Pendiente validación del solver Android.

<!-- // AVIATION: Lectura antes de la fase 4. -->
## Fase 4 · Perfil táctil y mando

Revisados TOUCH_CONTROLS.md, CONTROLLER_CONTROLS.md, las cabeceras y fuentes de code/input/touch y VehicleMappable. Game consulta Avatar 0 y TouchContextResolver selecciona el perfil por contexto. El HUD prioriza el editor, gestiona dedos por rol y borra las pulsaciones al cambiar de perfil. El stick a pie es dinámico y escribe ejes de personaje. Para vuelo se necesita un rectángulo configurable y un stick independiente. El arrastre de cámara ya llega a SuperCamController. Los iconos de flechas, joystick y funciones comunes están en TouchAssetManager. El editor estándar termina en frontend y tiene tres imágenes numeradas. Añadir la página del helicóptero al final, con un botón de confirmación. TouchControlsConfigurationManager enumera los perfiles tanto al guardar como al generar valores por defecto.
En sdlcontroller.cpp los hombros son Black y White. VehicleMappable asigna White al claxon, SuperCamCentral usa Black para cambiar la cámara. Leer por nombre como Mappable::Map, porque la enumeración de botones incluye entradas analógicas adicionales. UserController ya centra el stick y SDL invierte Y. Conservar el stick derecho, suprimir los conflictos solo para el piloto y retirar el remapeo provisional en aviation.cpp.

Pruebas de fase 4. Pasaron vuelo, daño, rotores y controles con Clang. Con el HUD real y dobles de servicios se simularon cuatro dedos, arrastre, cancelación, supresión al conectar el mando, retorno al coche y acceso y salida del cuarto diseño. La lectura de mando se probó con índices desordenados, gatillos parciales y desconexión. Queda probar persistencia y dispositivos físicos.

<!-- // AVIATION: Lectura previa de la fase 5. -->
## Fase 5 · Audio de cabina

Aviation/src/rotor_audio.hpp define RotorMixer independiente de Windows hasta la clase RotorAudio. heli.cpp 345–410 limita el sonido al piloto, conserva la parada al bajar, pausa en el menú y corta al abandonar la partida. Los cuatro WAV de assets/audio son PCM 16 bits, estéreo, 44100 Hz. EngineStart contiene 220672 cuadros, EngineStop 185856, LowRPM 68864 y HighRPM 67840. Buscar fmt y data por tamaño de chunk y respetar padding.
radsound/src/hal/win32/system.cpp crea el contexto OpenAL actual. En game.cpp el bucle de Android ya suspende el dispositivo al minimizar y actualiza SoundManager aun en pausa. GetSfxVolume y GetMasterVolume devuelven cero en silencio. Usar una fuente independiente para el jugador, cargar solo al encender y continuar sin sonido si los archivos faltan. Empaquetar los WAV por separado del repositorio.

Prueba de audio con los WAV reales, cabeceras de OpenAL Soft y una cola simulada. Pasaron arranque, bucles, volumen, pausa, reanudación, recuperación tras vaciar la cola y parada. El lector admitió un chunk JUNK impar con relleno y rechazó un WAV truncado, uno mono y archivos ausentes. La escucha en el teléfono queda pendiente.

<!-- // AVIATION: Revisión previa a la guía de la fase 8. -->
## Guía y revisión de archivos

Revisados README.md del port, LICENSE y ASSETS.md de Aviation. El aviso MIT local coincide con el original y solo cubre el código y los scripts de Aviation. El port no incluye una licencia general en la raíz de la revisión consultada. La comparación con upstream/master identificó 54 archivos modificados o añadidos, sin modelos, WAV, APK ni claves. Los archivos externos al módulo llevan la marca de integración. Pendientes firma estable, pruebas físicas y rendimiento.

Con el HUD y TouchControlsConfigurationManager reales, usando rutas locales simuladas de Android, se guardó el tamaño y posición del joystick, se reinició el gestor y se recuperaron los valores. Al restaurar solo el perfil del helicóptero se conservó el desplazamiento personalizado del coche.

<!-- // AVIATION: Lectura previa de carga del mapa y aterrizaje. -->
## Ruta de la Casa Dorada a la casa de Homero

TriggerVolumeTracker::CheckForActiveVolumes compara en 3D la posición del avatar con la esfera de cada volumen antes de llamar a TestVolume. RectTriggerVolume::Contains ignora el radio y exige estar dentro también en Y. RenderManager::HandleEvent activa y descarga sectores al entrar en los ZoneEventLocator. El vuelo puede saltarse los volúmenes de las calles. No proyectar interiores, misiones, puertas, eventos de muerte ni personajes.
PhysicsLocomotion mantiene el valor anterior en la caché si FindIntersection no encuentra terreno. Vehicle::GetGroundY promedia esa caché en vuelo. FlightModel exige contacto y una altura basada en el punto de despegue para cerrar el ciclo. BlocksExit en ai/state.cpp impide salir si el vehículo sigue en vuelo o con las cuatro ruedas sin contacto. Comprobar el suelo actual antes de asentarse, conservar la protección de salida en el aire.

El usuario confirmó el atajo sobre las colinas. RoadManager::FindPathElementsBetween devuelve tramos e intersecciones como en hudmap.cpp. FindClosestRoad excluye atajos y RoadSegment::GetPosition(t,0.5) calcula el centro. Seguir esa ruta únicamente para los disparadores de carga exterior. Guardar puntos por valor para no retener punteros al descargar. Mission::ResetPlayer usa el vehículo actual en carreras y GameplayManager lo conserva al salir. ParkedCarManager inicializa dump a true incluso dentro de 200 m. RaceObjective::mNextCollectible señala el control de carrera activo. Limitar la proyección de la carrera a ese control bajo el helicóptero, nunca a los puntos de la ruta auxiliar.

Prueba local de atajo con dos calles simuladas en ángulo. La trayectoria diagonal cruzó las dos zonas de carga en orden por la ruta auxiliar tanto de ida como de vuelta. Se comprobó el reinicio y la falta de calle. La prueba de vuelo distingue un aterrizaje estable sobre una pendiente del vuelo sin contacto. Falta validar el barrio, la salida y la vuelta al helicóptero en el juego.
