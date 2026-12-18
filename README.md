# casa_inteligente_mcxn947

Firmware bare-metal (superloop, sin RTOS) para la FRDM-MCXN947 que simula una casa
inteligente: el operador indica por la consola UART (VCOM, 115200 8N1) en qué habitación
hay ocupación y la placa enciende el LED correspondiente (rojo cocina, azul sala, verde
comedor), cuenta 30 segundos por consola y, durante esa ventana, solo acepta `free`.

## Estado

En desarrollo: hito H1 (estructura del repositorio y CI). Aún no hay código de firmware.

## Documentación

- Requerimientos: [`docs/requirements/FEAT-001-casa-inteligente-ocupacion.md`](docs/requirements/FEAT-001-casa-inteligente-ocupacion.md)
- Backlog: [`docs/requirements/backlog.md`](docs/requirements/backlog.md)
- Diseño: [`docs/design/DES-001-casa-inteligente-ocupacion.md`](docs/design/DES-001-casa-inteligente-ocupacion.md)

## Flujo de trabajo

Rama `main` para releases estables y `developer` para pre-releases. Los cambios entran
por PR con Conventional Commits.
