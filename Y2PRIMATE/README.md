# Y2PRIMATE by kddezis

Plugin VST3 para FL Studio: pegas el link de YouTube y baja el MP3.

## Compilar con GitHub (sin instalar nada)
1. Crea un repo en GitHub y sube todo este proyecto (incluida la carpeta `.github`).
2. Ve a la pestana **Actions** > "Build Y2PRIMATE" > **Run workflow** (tambien corre solo en cada push).
3. Cuando termine (unos 10 min), entra al run y baja el artifact **Y2PRIMATE-VST3-Windows**.
4. Descomprime y copia la carpeta `Y2PRIMATE.vst3` a `C:\Program Files\Common Files\VST3\`.
   yt-dlp y ffmpeg ya vienen dentro del plugin.
5. FL Studio: Options > Manage plugins > Find plugins. Cargalo en un slot FX del mixer.

## Compilar local (opcional)
    cmake -B build -G "Visual Studio 17 2022"
    cmake --build build --config Release
