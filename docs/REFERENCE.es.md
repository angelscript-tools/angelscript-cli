# Referencia

**[English](REFERENCE.md)** | **[Español](REFERENCE.es.md)**

## Comandos

| Comando | Hace |
| --- | --- |
| `asc script.as [args]` | Ejecuta `main()`. Los argumentos llegan al script con `getArgs()` |
| `asc --check script.as` | Solo compila |
| `asc --dap-port 9002 script.as` | Espera un depurador en el puerto 9002 y luego ejecuta |
| `asc --addon raylib script.as` | Carga un [addon](ADDONS.es.md) nativo (repetible) antes de compilar |
| `asc addon show \| install \| remove` | Ver, instalar (un release, una carpeta, un archivo o `--build`) y quitar [addons](ADDONS.es.md); `plugin` es un sinónimo |
| `asc --dump-predefined [--addon nombre] [--only-addons] [--format[=<ruta>]]` | Imprime la API que ven los scripts, addons incluidos (o solo los suyos), como stub `.as.predefined` |
| `asc --version`, `asc --help` | Muestra la versión o el uso |

Códigos de salida: **0** éxito o `void main()`, **1** error de compilación o de ejecución, **2** línea de comandos inválida. Un script con `int main()` aporta su propio código.

Incluido: cadenas y utilidades de cadenas, arrays, diccionarios, matemáticas, archivos, sistema de archivos, fecha y hora, utilidades de excepciones, `print`, `println`, `getArgs` y sockets TCP (`tcpConnect`, `tcpListen`).

## Ejemplos

| Script | Muestra |
| --- | --- |
| [`hello.as`](../examples/hello.as) | `getArgs()` y `println` |
| [`files.as`](../examples/files.as) | Escribir, leer, medir y borrar un archivo |
| [`sum.as`](../examples/sum.as) | Argumentos y el código de salida de `int main()` |
| [`tcp-echo.as`](../examples/tcp-echo.as) | Un cliente y un servidor TCP en un script. El puerto `0` elige uno libre, y la conexión que ya espera en la cola basta para probar ambos lados con un solo script |
| [`strings.as`](../examples/strings.as) | Dividir, unir, subcadenas, búsqueda y formato de números |
| [`listdir.as`](../examples/listdir.as) | Crear una carpeta, listar sus archivos ordenados y borrarla |
| [`dates.as`](../examples/dates.as) | Crear una fecha, sumar tiempo, comparar y restar |

## VS Code

1. Instala la [extensión de AngelScript](https://marketplace.visualstudio.com/items?itemName=Gaftherman.angelscript-gaftherman) y abre un archivo `.as`.
2. Pulsa F5. Sin `launch.json`, la extensión ejecuta el archivo abierto. Busca `angelscript`, `asc` o `angelscript-cli` en el PATH. Define `angelscript.runner.path` para usar otro ejecutable.
3. Para dejar la configuración en el proyecto, añade esto a `configurations` en `.vscode/launch.json`:

```json
{
  "type": "angelscript",
  "request": "launch",
  "name": "Run script",
  "program": "${file}"
}
```

### Soporte en el editor

[`examples/angelscript-cli.as.predefined`](../examples/angelscript-cli.as.predefined) describe cada tipo y función que registra la CLI (`string`, `array`, `dictionary`, `file`, `datetime`, `filesystem`, `TcpSocket`, `println`, `getArgs` y más), así que [AngelLSP](https://github.com/angelscript-tools/angelscript-lsp) revisa tus scripts sin marcar esos nombres como desconocidos. [`examples/angelscript.rules.json`](../examples/angelscript.rules.json) declara la versión del motor. Regenera el stub para otra compilación con `angelscript --dump-predefined > mi.as.predefined`. La generación de stubs viene de [angelscript-api-dumper](https://github.com/angelscript-tools/angelscript-api-dumper) y necesita AngelScript 2.39.0 o posterior.

## Formato del stub

Usa `--format` con `--dump-predefined` para aplicar el `.clang-format` más cercano, buscando desde el directorio actual hacia sus directorios superiores. Usa `--format=<ruta>` para leer un archivo concreto o el `.clang-format` de un directorio. `--dump-predefined` por sí solo aplica el formato predeterminado del generador.

| Clave de `.clang-format` | Efecto en el stub |
| --- | --- |
| `UseTab` | `Never` usa espacios. Cualquier otro valor no vacío usa tabulaciones |
| `IndentWidth` | Espacios por nivel de sangría. Si `IndentWidth` carece de un valor válido, se usa `TabWidth` |
| `BreakBeforeBraces` | `Allman` pone la llave de apertura en una línea nueva. `Attach` la deja en la misma línea |
| `MaxEmptyLinesToKeep` | `0` elimina la línea en blanco final. Un valor positivo la conserva |
| `ReferenceAlignment` | `Left`, `Right` o `Middle` ajusta los espacios alrededor de `&`. `Pointer` sigue `PointerAlignment` |
| `PointerAlignment` | `Left`, `Right` o `Middle` ajusta los espacios alrededor de `@` |

El lector admite líneas `Clave: valor`, comentarios `#` y comillas simples o dobles. Ignora `BasedOnStyle` y otras claves que no admite. El generador usa sus valores predeterminados para las opciones que quedan sin un valor aplicable según las reglas de la tabla.

Si la generación se completa, el código de salida es **0**. Si se usa `--format` sin `--dump-predefined`, la búsqueda automática no encuentra ningún `.clang-format` o la ruta indicada no existe o no se puede leer, la CLI imprime un error en stderr y sale con el código **2**.

## Depurar un script

Ejecuta el script con `--dap-port` y conecta VS Code:

```text
> asc --dap-port 9002 script.as
DAP listening on 127.0.0.1:9002
```

Añade esto a `configurations` en `.vscode/launch.json`, pon un punto de interrupción y pulsa F5:

```json
{
  "type": "angelscript",
  "request": "attach",
  "name": "Attach to asc",
  "host": "127.0.0.1",
  "port": 9002,
  "protocol": "dap"
}
```

<p align="center"><img src="https://raw.githubusercontent.com/angelscript-tools/angelscript-dap/main/docs/images/debugger-cli.gif" alt="VS Code conectado a un script que asc ejecuta en el Símbolo del sistema, avanzando paso a paso por addBonus" width="720"></p>

El depurador necesita AngelScript 2.36.0 o posterior (consulta [ENGINE_VERSIONS.md](https://github.com/angelscript-tools/angelscript-engine/blob/main/docs/ENGINE_VERSIONS.md)) y viene de [angelscript-dap](https://github.com/angelscript-tools/angelscript-dap). `--no-jit` y las sesiones del depurador usan el intérprete.
