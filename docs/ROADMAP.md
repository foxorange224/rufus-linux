# Rufus-Linux — Roadmap

Convención del proyecto: **una fase se define en este archivo antes de
implementarse**. Cada fase tiene objetivo, alcance y criterios de aceptación
cerrados; lo que no está listado queda fuera hasta que se acuerde en una fase
posterior. Las fases se implementan en commits pequeños y separados por tema.

Las fases 0 a 5 están cerradas. Las fases 6+ están identificadas, sin alcance
acordado.

## Fase 0 — Endurecimiento de seguridad del camino privilegiado (cerrada)

Objetivo: que la aplicación no pueda escribir en el disco del sistema.

- Bloqueo de discos de sistema en el punto de selección (UI y CLI).
- Sin descargas en tiempo de ejecución de binarios de arranque.
- Mensajes de error en lugar de fallos silenciosos en los pasos críticos.

Cerrada en `2e6c244`.

## Fase 1 — Higiene del repositorio (cerrada)

Objetivo: que clonar y compilar no dependa de artefactos generados.

- `.qm` fuera del control de versiones (`6f1ad93`).
- Modos de archivo normalizados: 30 archivos `100755` → `100644`,
  `start-build.sh` `100644` → `100755` (`7af31a6`).
- `tests/` versionado con `CMakeLists.txt`, smoke test e integration test
  (`b8020da`).

## Fase 2 — Defensa en profundidad del motor de escritura (cerrada)

Objetivo: que ninguna operación destructiva dependa de una comprobación hecha
minutos antes en la UI.

- Revalidación del dispositivo dentro de `FormatWorker::run()`
  (`TargetGuard`): ruta, `isSystem`, `isReadOnly`, tamaño, `geteuid() == 0` y
  comparación de tamaño/serie contra una enumeración fresca. Aborta antes de
  abrir el descriptor (`bb72d8b`, `91a78d6`).
- Aviso de escritura parcial: `finished()` lleva un cuarto argumento
  `partiallyWritten` y la ventana avisa de que la unidad ha quedado a medio
  escribir tras un fallo o cancelación (`91a78d6`).
- Cierre de huecos de `exitCode()` en las escrituras: `wipefs`, copia de
  FreeDOS y montaje de respaldo de UEFI:NTFS ya no continúan en silencio
  (`bb72d8b`).
- Fin del `dd` externo: `DriveWriter::writeZerosAt()` y `writeFileAt()`
  sustituyen los siete `dd` de `PartitionManager`, `BootloaderInstaller` y
  `FormatWorker` (`bb72d8b`).

Criterios de aceptación cumplidos: test de integración que intenta escribir en
un dispositivo marcado como sistema y comprueba que el worker aborta sin tocar
el dispositivo; `grep '"dd"'` = 0 en `src/`.

## Fase 3 — Verificación automática (cerrada)

Objetivo: que el CI diga "esto funciona" y no solo "esto compila".

- `-Wall -Wextra` en todos los objetivos y las 17 advertencias corregidas
  (`32075be`).
- Job de CI que configura con `-DRUFUS_BUILD_TESTS=ON` y ejecuta `ctest`
  (el test con loop device se salta solo sin root, código 77) (`32075be`).
- Tests de la lógica pura: `fsFromString`/`schemeFromString`,
  `detectByExtension`, tabla de tamaños de clúster y filtro de sistemas de
  archivos por bootloader (`32075be`).
- Job de CI con `lupdate` sobre una copia de los `.ts` que falla si divergen
  del código (`32075be`).
- Versión única: `project(VERSION)` genera `RufusVersion.h`, usado por
  `--version` y `setApplicationVersion()` (`32075be`).

## Fase 4 — i18n y distribución (cerrada)

Objetivo: que el proyecto se instale y se traduzca sin trabajo manual.

- 0 `unfinished` y 0 `vanished` en los 14 `.ts`; `lrelease` informa 232
  mensajes terminados por archivo (`21bd8ae`).
- Empaquetado `.deb` (`debian/`) sobre las reglas `install()` existentes, con
  `Depends`/`Recommends` de todas las herramientas invocadas (`74a9264`).
- `checkMissingDependencies()` cubre el conjunto real de herramientas
  (ms-sys, xorriso, rsync, sfdisk, parted, `mkfs.*`, ...) (`74a9264`).

## Fase 5 — Mantenibilidad (cerrada)

Objetivo: bajar el coste de cada cambio futuro sin cambiar comportamiento.

- Decisión sobre `src/libs/bled` (15.526 líneas nunca compiladas, GPLv2):
  **eliminado**. La extracción real usa `7z`; integrar la biblioteca exigía
  revisar la licencia archivo por archivo sin ganar funcionalidad. Se retira
  también su atribución del diálogo Acerca de.
- `MainWindow.cpp` empieza a partirse por los diálogos autocontenidos:
  `IsoHybridDialog` y `WueDialog` pasan a sus propios archivos (3.231 → 3.093
  líneas).
- Política de diálogos única: `MsgBox` en toda la aplicación, incluidos los
  avisos de elevación de `main.cpp`.
- `ROADMAP.md` versionado en `docs/` (este archivo).

## Fases identificadas, sin alcance acordado

- **Paridad de features con Rufus de Windows**: descarga integrada de ISOs,
  Windows To Go, modo "persistente" ampliado.
- **Reescritura de `MainWindow`**: solo extracción incremental; un refactor
  grande sobre una GUI sin tests de UI es la forma más rápida de romper cosas.
- **Internacionalizar los mensajes de log**: hoy son deliberadamente inglés
  (decisión recogida en el CHANGELOG 1.0.3).
- **Empaquetado adicional**: `PKGBUILD`, AppImage o flatpak.
