# Teip McRae

**Cambiá la afinación, el tono y la velocidad de una instrumental, adentro de tu DAW.** Cargás el beat en el plugin, suena con el Play de tu proyecto, movés tres perillas y arrastrás el WAV a la pista.

Hecho por un productor, para productores. Gratis. **Versión de prueba.**

![Teip McRae](docs/captura.png)

> 🇬🇧 *Teip McRae is a free AU/VST3 plugin for macOS that retunes (440 to 432, 442 or any reference), transposes and varispeeds a finished instrumental in sync with your DAW, then lets you drag the WAV out.*

## Qué hace

- **Fine Tune:** lleva el La de 440 Hz a cualquier valor entre 415 y 466, con el mismo BPM o como cinta.
- **Transpose:** 12 semitonos para arriba o para abajo, sin mover el tempo.
- **Varispeed:** tono y velocidad juntos. Con un botón lo igualás al BPM del proyecto.
- **Setlist:** puntos de partida por género.
- Las perillas se pueden automatizar y la sesión guarda todo.

## Instalar

1. Bajá **TeipMcRae-Mac.zip** y descomprimilo.
2. Abrí la Terminal, escribí `bash` y un espacio, arrastrá `instalar.sh` adentro y apretá Enter.
3. Reiniciá el DAW. En **Logic**: pista de instrumento de software, AU Instruments, DLT Records. En **Ableton**: Plug-ins, VST3, DLT Records, en una pista MIDI.

Trae AU (Logic), VST3 (Ableton, FL y otros) y una app suelta. Apple Silicon e Intel, macOS 11 o más nuevo. No está firmado por Apple; por eso el script de instalación.

## Usar

- El beat arranca en el comienzo del proyecto (compás 1) y sigue saltos y loops.
- Lo que escuchás es lo mismo que se exporta: WAV de 24 bits en Música, carpeta Teip McRae.
- Es un instrumento, pero no hace falta tocarle notas.

## Compilar

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --build build --config Release --target motor_prueba daw_prueba   # pruebas
```

JUCE se baja solo. Para seguir el proyecto con una IA, empezá por [AGENTS.md](AGENTS.md).

El personaje es una creación original hecha con IA; no representa a ninguna persona real. El nombre es un juego de palabras: el proyecto no tiene relación con ninguna artista ni cuenta con su aval.

---

Hecho por **Cacique** · [DLT Records](https://github.com/DLTREC) · con ayuda de Claude. Código propio bajo licencia MIT; las de terceros están en [LICENCIAS.md](LICENCIAS.md).
