# Addons

**[English](ADDONS.md)** | **[Español](ADDONS.es.md)**

Un addon es una biblioteca compartida que añade tipos y funciones a los scripts que ejecuta el CLI: una biblioteca gráfica, un motor de física, una base de datos. El CLI la carga con `--addon`, así que un script puede usarla sin un proyecto C++ propio.

```sh
asc --addon raylib game.as
```

## Usar un addon

`--addon` recibe un nombre o una ruta y se puede repetir:

| Valor | Significa |
| --- | --- |
| `raylib` | El addon `raylib`, buscado en las carpetas de abajo |
| `build/raylib` | Una carpeta que contiene `raylib.dll` (`libraylib.so` o `libraylib.dylib` fuera de Windows) |
| `build/raylib/raylib.dll` | La propia biblioteca |

Un nombre se busca en este orden, como `<carpeta>/<nombre>/<biblioteca>`:

1. cada carpeta de la variable de entorno `ASC_ADDON_PATH` (separadas por `;` en Windows y `:` en el resto);
2. `addons/` junto al ejecutable;
3. `../share/angelscript-cli/addons/` desde el ejecutable (donde el instalador de Linux y macOS deja el CLI);
4. `~/.angelscript/addons/`.

Los instaladores conservan la carpeta `addons/` al actualizar. El addon se carga antes de compilar el script, así que el compilador ve sus funciones. Si no se puede cargar, el CLI explica por qué y sale con el código **2**.

### Instalar y administrar addons

```sh
asc addon install Gaftherman/angelscript-raylib          # el último release de un repositorio de GitHub
asc addon install Gaftherman/angelscript-raylib@v0.1.0   # un tag concreto
asc addon install --build Gaftherman/angelscript-raylib  # compilarlo aquí (hacen falta git y cmake)
asc addon install ./mi-addon                             # una carpeta con addon.json, o un .tar.gz
asc addon show                                           # las carpetas buscadas y lo instalado
asc addon show raylib                                    # un addon: versión, estado, biblioteca, stub
asc addon remove raylib
```

`plugin` funciona como sinónimo de `addon`. Un addon se instala en `$ASC_ADDON_HOME`, o en `~/.angelscript/addons` si no está definida (`--dir <carpeta>` elige otra). `addon show` imprime primero esa carpeta, con las demás que busca, y una tabla con la versión de cada addon, la versión de AngelScript para la que se compiló y si funciona con este CLI.

Instalar un release descarga `<repo>-as<versión de AngelScript>-<windows|linux|macos>-<x64|x86|arm64>.tar.gz` del [release](https://docs.github.com/es/repositories/releasing-projects-on-github) del repositorio y lo comprueba con el archivo `.sha256` que lo acompaña, si existe. Necesita `curl` y `tar`, que incluyen Windows 10 y posteriores, macOS y Linux. Si el release no tiene build para tu versión de AngelScript o tu sistema, `--build` clona el repositorio (con sus submódulos), ejecuta `cmake` e instala `build/addon/<nombre>/`; en Windows ejecútalo desde un Developer Command Prompt.

La instalación es atómica. El addon se descomprime junto a su destino, se comprueba (`addon.json`, el número de ABI, la versión de AngelScript, la biblioteca) y solo entonces se mueve a su sitio, reemplazando una versión anterior. Si algo falla, nada cambia.

### Declarar los addons de un proyecto

Un script no puede pasar `--addon` cuando lo inicia un editor (el F5 de VS Code envía solo el script). Pon un `as.json` junto al script, o en cualquier carpeta superior:

```json
{
  "addons": [
    "raylib",
    "tools/mi-addon"
  ]
}
```

Se lee el `as.json` más cercano, una ruta relativa lo es respecto a ese archivo, y sus addons se cargan antes que los dados con `--addon`. `--no-project` ignora el archivo. Las demás claves se ignoran: el archivo es el manifiesto que ampliará el gestor de paquetes de [ROADMAP.md](ROADMAP.md).

### Soporte del editor

`angelscript --dump-predefined --only-addons --addon raylib > raylib.as.predefined` escribe el stub solo del addon, para que [AngelLSP](https://github.com/angelscript-tools/angelscript-lsp) lo complete y lo compruebe junto a `angelscript-cli.as.predefined` sin nada declarado dos veces. Por defecto el servidor de lenguaje carga un solo stub del espacio de trabajo; pon `"angelscript.predefined.active": "all"` en `.vscode/settings.json` para que cargue todos. Sin `--only-addons`, el stub contiene toda la API, la del addon incluida. `--addon` puede ir antes o después de `--dump-predefined`, y también se cargan los addons del `as.json` de la carpeta actual.

## Escribir un addon

El contrato es la cabecera [`include/angelscript-cli/addon.h`](../include/angelscript-cli/addon.h). Un addon exporta dos funciones C e incluye solo `angelscript.h`: la interfaz del motor son métodos virtuales, así que no enlaza ninguna biblioteca de AngelScript.

```cpp
#include <angelscript-cli/addon.h>

ASC_ADDON_INFO("sample", "0.1.0")

static int Add(int a, int b) { return a + b; }

ASC_ADDON_EXPORT int asc_addon_register(asIScriptEngine* engine, const asc_host_api* host)
{
    (void)host;
    return engine->RegisterGlobalFunction("int sample_add(int a, int b)", asFUNCTION(Add), asCALL_CDECL);
}
```

Devuelve un valor negativo desde `asc_addon_register` para negarte a cargar. Un ejemplo completo, compilado por la suite de pruebas, está en [`tests/addons/sample`](../tests/addons/sample).

`asc_host_api` da al addon `active_context` (el `asGetActiveContext` del CLI, para funciones llamadas desde un script), `log`, `addon_dir` (donde está su biblioteca, para sus propios datos) y la versión y las opciones de AngelScript del CLI.

### Reglas

- **El mismo AngelScript.** El CLI carga un addon solo si su número de ABI (`ASC_ADDON_ABI`) y la versión de AngelScript con la que se compiló son iguales a los del CLI. Compila el addon con el `angelscript.h` de la versión que usa el CLI (`asc --version`).
- **La misma familia de compilador.** MSVC en Windows, GCC o Clang en el resto. Una función que recibe un `string` u otro tipo C++ de la biblioteca estándar depende de la disposición que le da el compilador.
- **La memoria se queda de su lado.** El CLI de Windows enlaza el runtime de C de forma estática, así que cada módulo tiene su propio montón. Nunca liberes lo que reservó el otro lado; recibe argumentos `string &in`, léelos y copia lo que conserves.
- **Pasa valores pequeños.** Registra funciones que reciban `const Vector2 &in` o números, no estructuras por valor: la convención de llamada nativa de una estructura por valor difiere entre x64 System V, Windows y arm64.
- **Sin hilos hacia el motor.** Llama al motor solo desde el hilo que ejecuta el script.
- **No uses los add-ons de AngelScript del anfitrión.** `CScriptArray` y los demás add-ons viven en el CLI y no se exportan; registra tú los tipos que necesites o usa la convención de llamada genérica.

El número de ABI cambia solo cuando `addon.h` cambia de forma incompatible; el CLI nombra entonces ambos números en su error.

### Publicar un addon

Para que `asc addon install usuario/repo` funcione, el repositorio sigue tres convenciones ([angelscript-raylib](https://github.com/Gaftherman/angelscript-raylib) es el modelo):

- **`addon.json`** en la carpeta del addon. `name` es el de la carpeta y la biblioteca; `angelscript` es la versión para la que se compiló el addon.

  ```json
  {
    "name": "raylib",
    "version": "0.1.0",
    "abi": 1,
    "angelscript": "2.39.0",
    "description": "…"
  }
  ```

- **Una carpeta `<nombre>/`** con `addon.json`, la biblioteca (`<nombre>.dll`, `lib<nombre>.so` o `lib<nombre>.dylib`) y el stub `<nombre>.as.predefined`. Un archivo de release es esa carpeta en un `.tar.gz`, llamado `<repo>-as<versión de AngelScript>-<sistema>-<arq>.tar.gz` (sin la versión del addon en el nombre, para que `releases/latest/download/` funcione), con un archivo `<archivo>.sha256` al lado.
- **Para `--build`**, un `CMakeLists.txt` que deje esa misma carpeta en `build/addon/<nombre>/`.
