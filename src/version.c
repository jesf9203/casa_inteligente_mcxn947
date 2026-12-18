#include "version.h"

#include "version_generated.h"

/* Se conserva en el .elf aunque nadie la use (-Wl,--undefined=g_fw_version):
 * permite leer la versión del binario con strings o con el depurador. */
const char g_fw_version[] = FW_NAME " v" FW_VERSION_STRING;
