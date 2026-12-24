# Teip McRae: guía para seguir el proyecto

## Qué es
Plugin AU/VST3 (y app suelta) para afinar, transponer y hacer varispeed de una instrumental terminada. Las decisiones las toma Caci (Cacique), productor argentino de DLT Records. Se le habla en español rioplatense, directo y de productor a productor. Lo aprobado no se cambia sin preguntar, y nada se da por andando sin probarlo.

## Aprobado
Nombre Teip McRae; grabador, perillas y fuentes; personaje (diva rubia original); setlist, entrada de recital y show cortado; plugin en modo Cinta (el beat se carga adentro).

## Dónde quedamos (23/12/2026)
- Código 0.1 completo y subido. Las pruebas del motor y del DAW simulado pasan en Linux; la del motor también en GitHub.
- **Nunca se compiló en Mac.** Hasta ahora GitHub no asignó ninguna: los tres primeros intentos vencieron a los 15 minutos con "The job was not acquired by Runner". El cuarto (corrida 51482324968) estaba en cola.
- Próximo paso: que corra la compilación (`gh run rerun ID --failed` si venció), corregir lo que falle hasta que pasen las pruebas y `auval`, bajar `TeipMcRae-Mac` y dárselo a Caci para instalar.
- No publicar versión ni tag sin su ok.
- Personaje: es una diva inventada. No se reemplaza ni se retoca para parecerse a una persona real.

## Pendiente
- Que Caci lo escuche con beats reales en Logic y Ableton.
- Comprobar en Mac: arrastrar la entrada a la pista y soltar un beat sobre la ventana.
- Modo Canal: insertarlo sobre una pista que ya suena (Fine Tune y Transpose, con latencia).

## Mapa
| Ruta | Qué es |
|---|---|
| `Source/Motor.h` | Motor de audio, sin JUCE |
| `Source/Procesador.*` | Plugin: sincronía con el DAW, carga, exportación, sesión |
| `Source/Editor.*` | Ventana: sirve `web/` y conecta los botones |
| `web/index.html` | Interfaz. Si existe `window.teipHost` manda el plugin |
| `web/plugin.js` | Puente con el plugin y disposición apaisada |
| `tests/motor.cpp`, `tests/daw.cpp` | Afinación, ataques, saltos; y un DAW simulado |

## Reglas del motor
1. Tono sin tempo: estirar por `2^(t/12)` y después remuestrear por lo mismo. La transposición directa de la librería desafina los graves hasta unos 20 cents.
2. Cinta: sólo remuestreo sinc.
3. Con el DAW en Play la posición sale siempre de su línea de tiempo. Al soltar una perilla se vuelve a la grilla con un cruce corto.
4. En el hilo de audio no se reserva ni libera memoria, ni se espera una traba.
5. Exportación y escucha usan el mismo código.
6. En la interfaz, no reescribir el texto de un botón si no cambió: se pierden clics.

Después de tocar el motor o el procesador, correr las dos pruebas.
