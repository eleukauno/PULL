# PULL · 111

Plugin (VST3 / AU) para **FL Studio** y **Ableton** que descarga audio en **MP3 o WAV** y te deja arrastrarlo directo a una pista.

- **YouTube / SoundCloud / Bandcamp** → pegás el link y baja el audio (usa yt-dlp + ffmpeg)
- **Links directos** → `.mp3`, `.wav`, Google Drive, Dropbox (convierte el link solo)
- Lista de lo descargado → **arrastrás el archivo a la playlist de FL o a una pista de Ableton**
- Corre en segundo plano: el DAW no se traba mientras descarga
- El audio que pasa por la pista no se toca (el plugin es transparente)

## Descargar el plugin

1. Entrá a la pestaña **Actions** del repo → último build verde.
2. Bajá `PULL-Windows` o `PULL-macOS` (abajo, en *Artifacts*).
3. Copiá el plugin:
   - **Windows:** `PULL.vst3` → `C:\Program Files\Common Files\VST3\`
   - **Mac:** `PULL.vst3` → `~/Library/Audio/Plug-Ins/VST3/` y `PULL.component` → `~/Library/Audio/Plug-Ins/Components/`
4. Reescaneá plugins en el DAW.

## Uso

- **FL Studio:** cargalo en cualquier slot del Mixer (es un efecto). Plugin Manager → *Find plugins* si no aparece.
- **Ableton:** arrastralo a cualquier pista de audio desde *Plug-ins*.

1. La primera vez tocá **Instalar herramientas** (baja yt-dlp y ffmpeg, ~100 MB en Windows). Solo hace falta para YouTube/SoundCloud.
2. Pegá el link → elegí **MP3** o **WAV** → **DESCARGAR**.
3. Arrastrá el archivo de la lista a tu proyecto. Doble clic = lo muestra en la carpeta.

Los archivos van a `Música/PULL` (lo cambiás con **Carpeta...**). La carpeta y el formato se guardan con el proyecto.

En Mac, si preferís, `brew install yt-dlp ffmpeg` también funciona: el plugin los encuentra solo.
Si YouTube cambia algo y deja de bajar, tocá **Actualizar herramientas**.

## Compilar a mano

```bash
cmake -B build
cmake --build build --config Release
```

JUCE se descarga solo. Cada push a `main` compila Windows y Mac automáticamente.

---
Bajá solo audio que tengas derecho a usar (tus temas, beats con licencia, material libre o con permiso).
