# Guía rápida de uso (Ubuntu 22.04)

## 1. Obtén una ISO arrancable de Android-x86

Descarga una de https://www.android-x86.org/download
(recomendada: `android-x86_64-9.0-r2.iso`) y anota su ruta, por ejemplo
`~/Descargas/android-x86_64-9.0-r2.iso`. La ISO **no** viene dentro del
paquete (~900 MB, se distribuye por separado por el proyecto Android-x86).

## 2. Crea una instancia con esa ISO

```bash
soul --create "MiInstancia" --iso ~/Descargas/android-x86_64-9.0-r2.iso
```

Opciones extra de creación: `--cpus N --ram MB --storage GB
--width W --height H --dpi N --android X.Y`

## 3. Arráncala (abre una ventana QEMU en escritorio; VNC si no hay)

```bash
soul --start 1
```

- Sin KVM (`/dev/kvm`) QEMU usa emulación software (más lenta, pero funciona).
- Display: automático — GTK si hay sesión gráfica, si no `-display none` + VNC
  en `127.0.0.1:5901` (5900 + id). Puedes forzarlo con
  `SOUL_QEMU_DISPLAY=none|gtk|sdl`.

## 4. Usa la GUI

```bash
soul-android-gui     # o la entrada "Soul Android" del menú
```

La GUI crea, arranca, para y borra las mismas instancias que el CLI
(comparten `~/.soul-android/instances.json`).

## 5. ADB (una vez que Android haya arrancado dentro de la VM)

```bash
adb connect localhost:5557        # instancia 1 (5555 + 2*id)
soul --adb 1 "shell pm list packages"
soul --install 1 app.apk
```

## 6. Resto de comandos

```bash
soul --list [--json]
soul --stop 1 | --pause 1 | --resume 1 | --delete 1
soul --iso 1 /ruta/nueva.iso      # cambia la ISO de una instancia
soul --console                    # modo interactivo
soul --help
```

## Ubicación de datos

- Instancias: `~/.soul-android/instances.json`
  (sobrescribe con `SOUL_DATA_DIR`).

## Qué cambió respecto a upstream

| Problema en upstream v1.0.0 | Solución en este repo |
|---|---|
| Las instancias vivían solo en memoria (se perdían al cerrar el proceso) | Persistencia en `~/.soul-android/instances.json` |
| El CLI prometía `--delete/--install/--adb/--console` sin implementarlos | CLI completo, con `--list --json` y modo interactivo |
| QEMU arrancaba sin disco/ISO → "No bootable device" | `--iso` con `-cdrom -boot d`; sin ISO, error claro |
| `-cpu host` rompía QEMU sin KVM (máquinas virtuales) | Auto-detección KVM/TCG (`host` vs `max`) |
| Inyección de comandos vía el nombre de la instancia (`system()`) | Nombres y rutas con escape de shell |
| `adb_port` inconsistente (slot vs id) | Unificado con el hostfwd de QEMU (5555 + 2·id) |
| La GUI no llamaba al motor (stub) | GUI conectada: crear/arrancar/parar/borrar reales + diálogos de error |
| `soul --start` fallado devolvía exit 0 | Exit code no-cero en fallos (útil para scripts) |
