# Soul Android Emulator — guía en español

Motor + GUI **listos para usar en Ubuntu 22.04**. Este repositorio parte del
proyecto upstream ([dreamagent-xyz/soul-android-emulator](https://github.com/dreamagent-xyz/soul-android-emulator),
MIT) y añade correcciones y funcionalidad para que la emulación y la GUI
funcionen de verdad en Linux: persistencia de instancias, CLI completo,
arranque por ISO con QEMU, auto-detección KVM/TCG y GUI conectada al motor.
La lista completa de cambios está en [`packaging/USAGE.md`](packaging/USAGE.md).

## Instalación rápida (.deb listo para usar)

1. Entra en [Releases](../../releases) y descarga
   `soul-android-emulator_1.0.0-3_amd64.deb`.
2. Instálalo (apt resuelve e instala QEMU y ADB automáticamente):

   ```bash
   sudo apt install ./soul-android-emulator_1.0.0-3_amd64.deb
   ```

3. Listo: tienes `soul` (CLI), `soul_android` y `soul-android-gui` (GUI con
   Electron incluido), entrada de menú "Soul Android" y la guía en
   `/usr/share/doc/soul-android-emulator/USAGE.md`.

**Dependencias por separado (opcional).** Si instalas con `dpkg -i` en vez de
`apt install ./`, o quieres las dependencias a mano:

```bash
sudo apt update
sudo apt install -y qemu-system-x86 adb libgtk-3-0 libnss3 libasound2 libgbm1
```

`libc6` no hace falta pedirla: toda Ubuntu 22.04 trae glibc 2.35.

**Compatibilidad Ubuntu 22.04.** Verificado sobre el `.deb` publicado: los
binarios `soul`/`soul_android` exigen como máximo símbolos glibc **2.34** y
el runtime de Electron **2.17**; jammy trae **2.35**, por lo que instala y
ejecuta con margen. `Depends` declara `libc6 (>= 2.35)`, exactamente la
versión de Ubuntu 22.04.

## Arrancar Android

El único requisito extra es una **ISO de Android-x86** (~900 MB, no incluida):

```bash
# descarga, por ejemplo, android-x86_64-9.0-r2.iso de android-x86.org
soul --create "MiInstancia" --cpus 4 --ram 4096 --iso ~/Descargas/android-x86_64-9.0-r2.iso
soul --start 1
```

- Con escritorio: se abre una **ventana QEMU (GTK)**.
- Sin escritorio: VNC en `127.0.0.1:5901` (5900 + id).
- Con `/dev/kvm` usa aceleración KVM; sin él, emulación software.
- Para **headless/VM**: `SOUL_QEMU_DISPLAY=none soul --start 1`.

## Referencia rápida del CLI

```bash
soul --create <nombre> [--cpus N] [--ram MB] [--storage GB] [--width W] [--height H]
              [--dpi N] [--android X.Y] [--iso fichero.iso]
soul --list [--json]        # --json: salida legible por scripts/GUI
soul --start <id> | --stop <id> | --pause <id> | --resume <id> | --delete <id>
soul --iso <id> <fichero.iso>       # cambia la ISO de una instancia
soul --install <id> <app.apk>       # instala un APK por ADB (instancia en marcha)
soul --adb <id> "shell getprop ro.build.version.release"
soul --console                      # modo interactivo
```

Las instancias se guardan en `~/.soul-android/instances.json`
(sobrescribible con `SOUL_DATA_DIR`) y **comparten datos CLI y GUI**:
la GUI crea, arranca, para y borra instancias reales a través del motor,
y muestra los errores del motor (p. ej. falta de ISO) en diálogos nativos.

## ADB

```bash
adb connect localhost:5557          # instancia 1 (puerto = 5555 + 2·id)
soul --adb 1 "shell pm list packages"
soul --install 1 app.apk
```

## Compilar desde el fuente

Requisitos: `build-essential`, `cmake (>= 3.16)`, `nodejs/npm` (para la GUI).

```bash
# 1. Motor C (binarios compatibles con Ubuntu 22.04, glibc <= 2.35)
bash packaging/build-engine.sh

# 2. Tests del motor (30 aserciones, QEMU simulado)
bash packaging/test-engine.sh

# 3. Tests del puente GUI↔motor (12 aserciones)
node packaging/test-bridge.js

# 4. GUI: instalar el runtime de Electron en gui/
cd gui && npm install --omit=dev && cd ..

# 5. Probar la GUI
node gui/node_modules/electron/cli.js gui   # o empaqueta el .deb

# 6. Construir el .deb completo
bash packaging/build-deb.sh
```

Para ejecutar la GUI desde el árbol del repo, el puente busca el motor en
`build/debian/soul` (o en `/usr/bin/soul` si está instalado; se puede
forzar con `SOUL_ENGINE_PATH`).

## Qué incluye este repositorio

```
source/        Motor C (engine QEMU, sensores, red, ADB, persistencia)
gui/           Interfaz Electron conectada al motor (engine.js + UI)
packaging/     Scripts para compilar, testear y empaquetar el .deb
docs/          Documentación upstream
```

Licencia MIT (ver [LICENSE](LICENSE)); el proyecto original es de Soul Android Team.
