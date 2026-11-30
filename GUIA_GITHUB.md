# Guía: obtener SynthGuitar.exe y el VST3 con GitHub (sin instalar nada)

GitHub compilará el plugin por ti en sus servidores con Windows. No necesitas Visual
Studio, CMake ni saber programar. Tarda unos 10–15 minutos la primera vez.

## Parte 1 – Crear el repositorio

1. Entra a https://github.com e inicia sesión.
2. Arriba a la derecha pulsa **+ → New repository**.
3. En **Repository name** escribe `SynthGuitar`.
4. Elige **Public** (gratis e ilimitado para compilar). *Private* también funciona,
   pero tiene un límite mensual de minutos de compilación.
5. No marques nada más (ni README, ni .gitignore). Pulsa **Create repository**.

## Parte 2 – Subir los archivos

1. Descomprime `SynthGuitar_proyecto.zip` en una carpeta de tu PC.
   (Activa "Elementos ocultos" en el Explorador si no ves la carpeta `.github`.)
2. En la página de tu repositorio nuevo pulsa el enlace **uploading an existing file**.
3. Arrastra **todo el contenido de la carpeta descomprimida** (no el .zip) a la
   ventana del navegador: `CMakeLists.txt`, `PluginProcessor.h`, `PluginProcessor.cpp`,
   `PolyPitch.h`, `build.bat`, `.gitignore`, `README.md`, `GUIA_GITHUB.md` y la
   carpeta `.github`.
4. Abajo pulsa **Commit changes** (el botón verde).

### Comprobar que la carpeta `.github` se subió

En la lista de archivos del repositorio debe aparecer `.github`. Si **no** aparece
(a veces el navegador la ignora al arrastrar):

1. Pulsa **Add file → Create new file**.
2. En el nombre escribe exactamente: `.github/workflows/build.yml`
   (al escribir cada `/` se crea una carpeta).
3. Abre `build.yml` de tu PC con el Bloc de notas, copia todo el texto y pégalo ahí.
4. Pulsa **Commit changes**.

## Parte 3 – Compilar

1. Abre la pestaña **Actions** del repositorio.
2. Verás una ejecución llamada **Build SynthGuitar (Windows)** que arrancó sola al subir
   los archivos. Si no hay ninguna: elige el workflow a la izquierda y pulsa
   **Run workflow → Run workflow**.
3. Espera: círculo amarillo = compilando, ✅ verde = listo, ❌ rojo = error.

## Parte 4 – Descargar

1. Haz clic en la ejecución terminada (✅).
2. Baja hasta la sección **Artifacts** al final de la página.
3. Descarga:
   - **SynthGuitar-Standalone-Windows** → contiene `SynthGuitar.exe` (para probar ya).
   - **SynthGuitar-VST3-Windows** → contiene `SynthGuitar.vst3` (para Ableton).
4. Descomprime los .zip.

Si sale ❌ rojo: entra a la ejecución, abre el paso en rojo, copia las últimas
líneas del error y pásamelas para corregirlo.

## Parte 5 – Probar el Standalone

1. Haz doble clic en `SynthGuitar.exe`. Windows puede mostrar "Windows protegió su PC"
   (porque el programa no está firmado): pulsa **Más información → Ejecutar de todas formas**.
2. Pulsa **Options** (arriba a la izquierda) → **Audio/MIDI Settings**.
3. Elige tu interfaz de audio. Si tiene driver **ASIO**, úsalo (menos latencia).
4. **Desmarca "Mute audio input"**: viene activado por defecto para evitar acoples y,
   si lo dejas, no oirás nada.
5. Buffer: 64 o 128 muestras. Usa audífonos para evitar acople.
6. Cambia **Voices** entre Mono (menos latencia, para solos) y Poly (acordes).

## Parte 6 – Instalarlo en Ableton Live

1. Copia la carpeta `SynthGuitar.vst3` a `C:\Program Files\Common Files\VST3\`
   (Windows pedirá permiso de administrador).
2. En Ableton: **Options → Preferences → Plug-ins** → activa **Use VST3 System Folders**
   → pulsa **Rescan**. (VST3 requiere Live 11 o superior.)
3. Crea una pista de audio con la entrada de tu guitarra, ponle **Monitor: In**
   y arrastra SynthGuitar desde **Plug-ins** a la pista.

## Cuando quieras cambiar algo

Edita el archivo en GitHub (lápiz ✏️ → **Commit changes**) y cada cambio se vuelve a
compilar solo; descargas el nuevo .exe de la pestaña Actions.
