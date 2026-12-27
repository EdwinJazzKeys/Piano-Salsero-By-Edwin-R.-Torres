# Piano Salsero 0.1 (fuente; la parte JUCE aún sin compilar ni probar)

## Compilar
GitHub: repositorio NUEVO, sube todo (incluida `.github`), Actions > Build VST3, descarga el artefacto.
Windows: Visual Studio 2022, CMake, Git; `cmake -B build` y `cmake --build build --config Release`.
Instalar: copia `Piano Salsero.vst3` a `C:\Program Files\Common Files\VST3`.

## Sonido de piano (obligatorio)
Coloca WAV/FLAC en `Documentos\PianoSalsero\Samples`, con nombres como `C4v8.wav` o `D#3v12.wav`
(formato de Salamander Grand Piano, gratuito; revisa su licencia y da el crédito que pida).
Para ahorrar memoria, copia solo las capas v4, v8, v12 y v15.

## Uso
Toca un acorde desde C2 (nota 36). Notas 24-29: Principal, A, B, Fill, Intro, Final. CC1: intensidad.
Program change: elige montuno. Doble clic en la lista: favorito. Presets: los del DAW.

## Antes de vender
Los nombres de artistas y los rostros de la imagen requieren permiso de sus titulares o herederos.
Las colecciones son solo etiquetas: no hay transcripciones ni estilo específico de cada artista.

## Pendiente
MIDI learn, 2/4 y 6/8, cuantización y longitud de patrón, round-robin, resonancia de liberación,
carga de patrones propios, gestor de presets y colecciones propias dentro del plugin.
