# AngelScript CLI

**[English](../README.md)** | **[Español](README.es.md)**

Ejecuta, comprueba y depura scripts de AngelScript desde la terminal, como ejecutas Python o Node. Un programa pequeño con archivos, cadenas, fechas y sockets TCP incluidos.

<p align="center"><img src="images/example-hello.png" alt="hello.as abierto en VS Code y asc ejecutándolo en la terminal" width="720"></p>

## Instalación

| Sistema | Comando |
| --- | --- |
| Windows | Descarga `angelscript-cli-<versión>-windows-x64-setup.exe` desde [Releases](https://github.com/angelscript-tools/angelscript-cli/releases/latest) y ejecútalo. |
| macOS | Descarga `angelscript-cli-<versión>-macos-arm64.pkg` (Apple silicon) o `-macos-x64.pkg` (Intel) desde [Releases](https://github.com/angelscript-tools/angelscript-cli/releases/latest) y ábrelo. |
| Linux (Debian, Ubuntu) | Descarga `angelscript-cli-<versión>-linux-x64.deb` desde [Releases](https://github.com/angelscript-tools/angelscript-cli/releases/latest) y ejecuta `sudo apt install ./angelscript-cli-<versión>-linux-x64.deb` en esa carpeta. |

Sin permisos de administrador, ejecuta uno de estos. El script reemplaza una instalación anterior de la misma carpeta y avisa si otra copia del `PATH` la tapa. Define antes `ANGELSCRIPT_CLI_REMOVE_OTHERS=1` para quitar también esas copias. El instalador de Windows lista las instalaciones anteriores en su propia página y quita las que dejes marcadas.

PowerShell en Windows:

```powershell
irm https://raw.githubusercontent.com/angelscript-tools/angelscript-cli/main/scripts/install.ps1 | iex
```

Shell en Linux y macOS:

```sh
curl -fsSL https://raw.githubusercontent.com/angelscript-tools/angelscript-cli/main/scripts/install.sh | sh
```

Abre una terminal nueva y ejecuta `asc --version`. Los pasos del instalador, las otras arquitecturas y sus opciones están en [INSTALL.es.md](INSTALL.es.md).

## Ejemplos

Cada script está en [`examples/`](../examples). `asc --check script.as` compila sin ejecutar.

<p align="center"><img src="images/example-files.png" alt="files.as abierto en VS Code y asc ejecutándolo" width="720"></p>
<p align="center"><em>Archivos: escribir, leer, listar y borrar.</em></p>

<p align="center"><img src="images/example-sum.png" alt="sum.as abierto en VS Code con el código de salida en la terminal" width="720"></p>
<p align="center"><em>Argumentos y códigos de salida: <code>main()</code> devuelve el código del proceso.</em></p>

<p align="center"><img src="images/example-tcp-echo.png" alt="tcp-echo.as abierto en VS Code y asc ejecutándolo" width="720"></p>
<p align="center"><em>Sockets TCP: un cliente y un servidor en un solo script.</em></p>

<p align="center"><img src="images/example-strings.png" alt="strings.as abierto en VS Code y asc ejecutándolo" width="720"></p>
<p align="center"><em>Cadenas: dividir, unir, buscar y dar formato.</em></p>

<p align="center"><img src="images/cmd-run.png" alt="Un Símbolo del sistema normal ejecutando los mismos scripts" width="720"></p>
<p align="center"><em>No hace falta un editor: cualquier terminal los ejecuta.</em></p>

## Usar con VS Code

1. Instala la [extensión de AngelScript](https://marketplace.visualstudio.com/items?itemName=Gaftherman.angelscript-gaftherman) y abre un archivo `.as`.
2. Pulsa F5. Sin `launch.json`, la extensión ejecuta el archivo abierto con `asc`.
3. Para depurar, ejecuta `asc --dap-port 9002 script.as` y conecta.

Para dejar la ejecución configurada, añade esto a `configurations` en `.vscode/launch.json`:

```json
{
  "type": "angelscript",
  "request": "launch",
  "name": "Run script",
  "program": "${file}"
}
```

<p align="center"><img src="images/vscode-run.gif" alt="Escribiendo asc files.as en la terminal de VS Code" width="720"></p>

<p align="center"><img src="https://raw.githubusercontent.com/angelscript-tools/angelscript-dap/main/docs/images/debugger-cli.gif" alt="VS Code conectado a un script que asc ejecuta en el Símbolo del sistema, avanzando paso a paso por addBonus" width="720"></p>

El stub del editor, la configuración de depuración y la lista de comandos están en [REFERENCE.es.md](REFERENCE.es.md).

## Compilar desde el código fuente

```sh
git clone https://github.com/angelscript-tools/angelscript-cli.git
cd angelscript-cli
git submodule update --init
cmake --preset windows-x64
cmake --build --preset windows-x64
ctest --preset windows-x64
```

Preajustes: **windows-x64**, **windows-x86**, **linux-x64**, **linux-x86**, **linux-arm64**, **macos**. El JIT opcional, las bibliotecas por adelantado y otras versiones de AngelScript están en [BUILDING.es.md](BUILDING.es.md).

## Documentación

- [Instalación](INSTALL.es.md) — el instalador de Windows paso a paso, paquetes y scripts.
- [Referencia](REFERENCE.es.md) — comandos, códigos de salida, VS Code, depuración y soporte del editor.
- [Addons](ADDONS.es.md) — instala bibliotecas nativas con `asc addon install`, cárgalas con `--addon` o `as.json` y escribe las tuyas.
- [Compilar](BUILDING.es.md) — compilar desde el código, JIT, AOT y otras versiones de AngelScript.
- [Versiones del motor](https://github.com/angelscript-tools/angelscript-engine/blob/main/docs/ENGINE_VERSIONS.md) — qué admite cada versión.
- [Grabar las capturas](DEMOS.md) (en inglés) — cómo se generan las imágenes.
- [CHANGELOG.md](../CHANGELOG.md) — historial de versiones.

## Hoja de ruta

- Gestión de paquetes para las versiones de AngelScript.
- Compilaciones con JIT en todos los destinos, incluido AOT en 32 bits y macOS.

El plan y su comparación con los otros JIT de AngelScript están en [ROADMAP.md](ROADMAP.md) (en inglés).

## Soporte

Abre una [incidencia](https://github.com/angelscript-tools/angelscript-cli/issues) para el programa de línea de comandos, los instaladores y las versiones del motor. Incluye la salida de `angelscript --version`, tu sistema operativo y un script corto que reproduzca el problema. Los problemas del depurador van a [angelscript-dap](https://github.com/angelscript-tools/angelscript-dap/issues) y los del editor a [angelscript-lsp](https://github.com/angelscript-tools/angelscript-lsp/issues). Para ayudar, lee [CONTRIBUTING.es.md](CONTRIBUTING.es.md).

## Relacionados

| Proyecto | Uso |
| --- | --- |
| [angelscript-lsp](https://github.com/angelscript-tools/angelscript-lsp) | Soporte del editor para VS Code |
| [angelscript-mcp](https://github.com/angelscript-tools/angelscript-mcp) | Servidor MCP para que los agentes de IA comprueben y naveguen scripts |
| [angelscript-agent-kit](https://github.com/angelscript-tools/angelscript-agent-kit) | Skill e instalación en un paso para Claude Code, Codex, Gemini CLI y Antigravity |
| [angelscript-dap](https://github.com/angelscript-tools/angelscript-dap) | El núcleo del depurador detrás de `--dap-port` |
| [angelscript-debugger-example](https://github.com/angelscript-tools/angelscript-debugger-example) | Una aplicación que muestra cómo usar el depurador |
| [angelscript-jit](https://github.com/angelscript-tools/angelscript-jit) | Compilador JIT opcional |
| [angelscript-engine](https://github.com/angelscript-tools/angelscript-engine) | Soporte de versiones antiguas de AngelScript |
| [tree-sitter-angelscript](https://github.com/angelscript-tools/tree-sitter-angelscript) | Gramática de Tree-sitter que usa el servidor de lenguaje |
| [angelscript-api-dumper](https://github.com/angelscript-tools/angelscript-api-dumper) | Escribe stubs `.as.predefined` desde un motor en ejecución |

### Proyectos similares

- [sashi0034/angel-lsp](https://github.com/sashi0034/angel-lsp): otro servidor de lenguaje de AngelScript, con stubs de aplicaciones.
- [asumagic/angelsea](https://github.com/asumagic/angelsea): el JIT del que [angelscript-jit](https://github.com/angelscript-tools/angelscript-jit) es fork.

## Créditos

AngelScript CLI se apoya en el trabajo de estos proyectos. Sus licencias se reproducen en [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) y se incluyen en cada paquete.

| Proyecto | Licencia | Uso |
| --- | --- | --- |
| [AngelScript](https://github.com/anjo76/angelscript) de Andreas Jönsson | zlib | El lenguaje y su runtime |
| [angelscript-dap](https://github.com/angelscript-tools/angelscript-dap) | MIT | Núcleo del Debug Adapter Protocol |
| [cppdap](https://github.com/google/cppdap) | Apache-2.0 | Biblioteca del Debug Adapter Protocol |
| [nlohmann/json](https://github.com/nlohmann/json) | MIT | JSON, a través de cppdap |

## Licencia

Este repositorio está bajo la [licencia MIT](../LICENSE).
