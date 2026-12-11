<div align="center">

<img src="assets/app-icon0.png" width="112" alt="Icono de Miami YTRadio">

# Miami YTRadio

**Tu música de YouTube Music, en directo en la radio de Miami Simulator, en una PS5 con jailbreak.**

[![Release](https://img.shields.io/github/v/release/tepaseointenso/miami-ytradio?label=release&color=C9349B)](../../releases/latest)
[![Licencia: GPL-3.0](https://img.shields.io/badge/licencia-GPL--3.0-7B208F)](LICENSE)
![Plataforma: PS5](https://img.shields.io/badge/plataforma-PS5%20(jailbreak)-3B146B)
![Estado: proyecto hobby](https://img.shields.io/badge/estado-proyecto%20hobby-FF9B55)

[English](README.md) · **Español**

<img src="docs/images/wheel-es.jpg" width="90%" alt="La emisora en la rueda de radio: playlist, tema, artista, aleatorio y L2 / R2">

</div>

---

## Contenido

- [Qué es](#qué-es)
- [Funciones](#funciones)
- [Requisitos](#requisitos)
- [Compatibilidad con otros mods y parches](#compatibilidad-con-otros-mods-y-parches)
- [Instalación](#instalación)
- [Cómo se usa](#cómo-se-usa)
- [Solución de problemas](#solución-de-problemas)
- [Limitaciones conocidas](#limitaciones-conocidas)
- [Compilar desde el código](#compilar-desde-el-código)
- [Sobre este proyecto](#sobre-este-proyecto)
- [Créditos y licencia](#créditos-y-licencia)

## Qué es

Miami YTRadio es un payload para PS5 con jailbreak que añade **una emisora más a la rueda de radio de Miami
Simulator**, tanto en los vehículos como cuando tu personaje escucha música con audífonos en el juego. La emisora reproduce **YouTube Music**: tus playlists, tus canciones que te gustan, playlists públicas o
cualquier canción que busques.

La propia consola hace todo el trabajo: busca, descarga y decodifica la música, así que no hace falta tener un
ordenador encendido. Se controla desde una página web que sirve la PS5, en el móvil, en el ordenador o en el
navegador de la consola.

**No necesitas ninguna cuenta:** funciona sin iniciar sesión en nada. Busca cualquier canción o pega un enlace y
suena. Iniciar sesión con tu cuenta de YouTube es opcional: añade tus propias playlists y, en un futuro, quizá
también una mejor calidad de sonido.

## Funciones

| | |
|---|---|
| 📻 **Emisora propia** | La última de la rueda, con el nombre de la playlist que suena, y su icono es la portada de esa playlist (o del podcast, o la imagen de la emisora GTA). Como las emisoras del juego, la rueda muestra el tema y el artista bajo el nombre de la playlist, y los controles. |
| 🔐 **Tu cuenta de YouTube** *(opcional)* | Inicio de sesión con código de TV, sin contraseñas ni cookies. Tus playlists, también las privadas y «Música que me gusta», aparecen en la página. En un futuro quizá permita también una mejor calidad de sonido. |
| 🔎 **Búsqueda de canciones** | Busca una canción o un artista y tócala: suena al momento y después la radio sigue con tu playlist. |
| 🔗 **Sin cuenta también** | Todo funciona sin iniciar sesión: busca canciones o pega el enlace de una playlist pública u oculta, o de una canción suelta. |
| 🎮 **Atajos del mando** | Con la rueda de radio abierta sobre la emisora (**izquierda de la cruceta** pulsada), **R2** pasa a la siguiente, **L2** vuelve a la anterior, **□ Cuadrado** activa o desactiva el aleatorio (mantenlo para darle *Me gusta*) y **△ Triángulo** ajusta el volumen (bajo, medio, alto). El texto cambia al momento. La rueda de armas, el maletero y conducir nunca cambian la canción. |
| 📻 **Radios del juego** | Las radios que encuentras por el mapa también ponen la emisora, con el tema y los controles. |
| 🔀 **Aleatorio** | Reproduce la playlist en orden aleatorio, sin repetir canciones. Actívalo desde la página o con **□ Cuadrado** en la rueda. **R2** / **L2** siguen ese orden también. En una emisora de GTA, reproduce sus canciones en orden aleatorio. |
| 🎙️ **Radios de otros juegos** | Todas las emisoras de todos los GTA, de III a V (105 de 8 juegos, con Liberty City Stories, Vice City Stories y Chinatown Wars, con las habladas y las de GTA Online), con sus locutores y anuncios, a un toque en la página: las más conocidas en una fila al principio de *¿Qué quieres escuchar?*, con chips para filtrarla por juego, y todas en la pestaña *GTA Radios*. Son grabaciones publicadas en YouTube, y la rueda y la página muestran la canción que suena en cada momento dentro de la emisora. |
| 🎧 **Podcasts** | Busca un podcast en la pestaña *Podcasts*, o pega el enlace de un podcast de YouTube Music, y suena como una emisora: su portada en la rueda, el episodio bajo el nombre del podcast, y **R2** / **L2** (o *Siguiente* / *Anterior* en la página) pasan al episodio siguiente / anterior. La cola muestra los episodios, y la radio recuerda el episodio por el que ibas. |
| ♾️ **Radio sin fin** | Al acabar la cola, la radio sigue con canciones parecidas (u otras emisoras, si sonaba una emisora) en vez de volver a empezar. Se puede desactivar en la página. |
| ♥ **Me gusta** | Mantén **□ Cuadrado** en la rueda, o toca el corazón en la página, para añadir la canción a tu «Música que me gusta» (necesita tu cuenta). |
| 📋 **Cola e historial** | La cola siempre a la vista en la página (al lado de todo en el ordenador, justo después de «Sonando ahora» en el móvil), con la canción que suena y la siguiente marcadas y un buscador para playlists largas. Sube o baja canciones, quítalas, pon un resultado de búsqueda a continuación y mira las últimas 50 canciones que sonaron. |
| 🔔 **Avisos de canción** *(opcional)* | Una notificación en la consola con cada canción nueva. |
| 📱 **App en la pantalla de inicio** | El icono *Miami YTRadio* abre el navegador de la consola con un código QR, para configurarla desde el móvil en segundos. |
| 🌐 **Español e inglés** | La página, las notificaciones y los textos de la rueda siguen el idioma del juego (el de la consola hasta que abres la rueda de radio por primera vez). |

<div align="center"><img src="docs/images/app-qr-es.jpg" width="72%" alt="La app de la pantalla de inicio: un código QR para configurar la radio desde el móvil"></div>

## Requisitos

| | |
|---|---|
| **Consola** | PS5 con jailbreak, un cargador de payloads ELF en el puerto **9021** (por ejemplo elfldr) y **kstuff** cargado. Debería funcionar en la mayoría de firmwares: mira [Firmware](#firmware) más abajo. El payload **no** necesita ShadowMount ni KrakenMount (solo para abrir el juego, si tu copia se ejecuta desde una imagen montada). |
| **Juego** | **Miami Simulator, `PPSA38500`, versión 01.002.001.** Otras versiones no son compatibles: el payload las detecta y no hace nada. |
| **Red** | La PS5 con Internet. El móvil o el ordenador tienen que estar en la **misma red** que la consola para abrir la página. |
| **Cuenta de YouTube** | **No hace falta.** Sin cuenta funcionan la búsqueda, las playlists públicas u ocultas y los enlaces de canciones. Con cuenta, además, tus propias playlists. |

### Firmware

Miami YTRadio debería funcionar en la gran mayoría de firmwares, en PS5 y PS5 Pro, siempre que haya un jailbreak que
funcione con kstuff. Estos están confirmados:

| Firmware | Estado | Notas |
|---|---|---|
| **10.01** | ✅ Confirmado | |
| **11.60** | ✅ Confirmado | |
| **13.20** | ✅ Confirmado | PS5 Pro, kstuff-ng v1.02 |
| **13.40** | ✅ Confirmado | |
| **13.60** | ✅ Confirmado | |
| Otros | Debería funcionar | Con un jailbreak que funcione y kstuff. Si lo pruebas, cuéntalo en un issue. |

> [!NOTE]
> Miami YTRadio funciona por sí solo. Si usas otro mod o parche de radio que añada una emisora personalizada,
> desactiva esa emisora: los dos usan la misma emisora oculta del juego.

## Compatibilidad con otros mods y parches

Desde la v1.0.5, Miami YTRadio busca por sí solo un hueco libre en la memoria del juego, así que puede convivir con
otros mods que modifican el juego. Probado con los parches de VI-Patch del Patch Manager (PS Patch System) para la
versión 01.002.001 y con la generación de fotogramas:

| Parche | Estado | Notas |
|---|---|---|
| **No Motion Blur**, **No Bloom**, **No Camera Shake**, **No Vignette**, **No Dark Edges**, **No depth of field**, **No lens flare**, **Skip intro logos**, **Close game fix**, **Weather fix**, **Mandy replaces Lucia**, **Freecam** | ✅ Funciona | Probados todos a la vez junto con Miami YTRadio. |
| **No clothing** | ✅ Funciona | La emisora suena en vehículos. A pie con los audífonos puestos **no** suena. |
| **Gyro aim** | ✅ Funciona | Los dos funcionan a la vez. Necesita Miami YTRadio v1.0.3 o posterior: con versiones anteriores la emisora no aparece con este parche activado. |
| **First person** | ❔ Sin confirmar | En mi consola este parche cierra el juego por sí solo, incluso sin Miami YTRadio, así que no pude probarlos juntos. |
| **Custom radio** (payload de VI-Patch) | ❌ No combinar | Miami YTRadio usa esa misma emisora oculta y los dos chocan. |
| **ps5-mvfg** (generación de fotogramas) | ✅ Funciona | Necesita Miami YTRadio **v1.0.5** o posterior. Con versiones anteriores la emisora podía no aparecer o el juego cerrarse. |
| **Weather fix** + **ps5-mvfg** a la vez | ❌ No combinar | Estos dos chocan entre sí, incluso sin Miami YTRadio (pantalla negra o la consola se apaga). Si usas ps5-mvfg, desactiva el Weather fix y usa en su lugar la opción *Dynamic weather* del menú de ps5-mvfg. |
| Todos los demás | ❔ Deberían funcionar | Todavía no se han probado en el juego, pero ninguno escribe en las partes del juego que modifica Miami YTRadio. |

¿Probaste otro parche? Abre un issue contando cómo te fue y se añadirá a esta tabla.

## Instalación

1. **Descarga** `miami-ytradio.elf` de la [última release](../../releases/latest).
2. **Envíalo a la consola** con tu cargador de payloads en el puerto 9021. Sirve cualquiera de estas opciones:
   - una app para enviar payloads desde el ordenador (por ejemplo PS5Upload);
   - tu gestor de payloads en la consola;
   - desde una terminal:
     ```bash
     nc <IP-de-la-PS5> 9021 < miami-ytradio.elf
     ```
   Se puede enviar antes o después de abrir el juego.
3. **Espera la notificación.** La PS5 muestra la dirección de configuración, por ejemplo
   `http://192.168.1.50:9201`. La primera vez aparece además el icono **Miami YTRadio** en la pantalla de inicio.
4. *(Opcional)* **Carga automática.** Para que arranque solo tras cada jailbreak, añádelo a la lista de carga
   automática de tu gestor de payloads.

**Repositorio para Payload Manager:** también puedes añadir este proyecto como repositorio en Payload Manager, para
que aparezca ahí con sus actualizaciones. Añade una fuente nueva con esta dirección:

```
https://raw.githubusercontent.com/tepaseointenso/miami-ytradio/main/payloads.json
```

**Para actualizar**, envía la versión nueva de la misma forma. Sustituye sola a la que está funcionando: no hace
falta reiniciar el juego y la emisora nunca se duplica. Aun así, conviene guardar la partida antes.

## Cómo se usa

### 1. Abre la página de configuración

Tienes tres formas:
- **Desde el móvil:** abre el icono *Miami YTRadio* en la pantalla de inicio de la PS5 y escanea el código QR.
- **Desde el ordenador o el móvil:** escribe la dirección de la notificación, por ejemplo `http://192.168.1.50:9201`.
- **En la consola:** abre el icono y pulsa *Configurar aquí, en la consola*.

### 2. Elige qué suena

| Pestaña | Qué hacer |
|---|---|
| **Mis playlists** | Pulsa **Conectar con YouTube**, abre en el móvil la dirección que aparece, escribe el código y acepta. Aparecen tus playlists; toca una para que suene. El botón de repetir de una playlist la marca para el ciclo de mantener **R2 / L2** en la rueda. |
| **Buscar** | Escribe una canción o un artista y toca un resultado. Suena al momento y después la radio vuelve a tu playlist. |
| **Podcasts** | Busca un podcast y tócalo. Empieza por el principio de su lista (normalmente el episodio más reciente); **R2** o *Siguiente* pasan al siguiente. |
| **Pegar enlace** | Pega un enlace de YouTube o YouTube Music a una playlist, un podcast o una canción y pulsa **Reproducir**. |

### 3. Escúchala en el juego

Sube a un vehículo, o ponle los audífonos a tu personaje, y abre la rueda de radio. **La emisora es la última de la rueda.** Desde la página puedes pausar,
cambiar de canción, activar el aleatorio, ajustar el volumen o elegir un tema de la cola cuando quieras.

Como una emisora de verdad, la música sigue sonando aunque no la estés escuchando: bájate del auto un rato y, al
volver a sintonizarla, la canción habrá avanzado (o ya será otra). Al pausar el juego también se pausa.

Mantén pulsada la **izquierda de la cruceta** para abrir la rueda de radio. Mientras está abierta sobre la emisora,
**R2** / **L2** cambian de canción y **□ Cuadrado** activa o desactiva el aleatorio (mantenido un segundo, le da *Me gusta* a la canción). En un vehículo o con audífonos, **△ Triángulo** cambia entre volumen
bajo, medio y alto (las radios del mapa tienen el control de volumen propio del juego). Al soltar la izquierda, esos
botones vuelven al juego: cambiar de arma, abrir el maletero o acelerar nunca cambian la canción. Puedes pulsar
R2 / L2 varias veces seguidas: la rueda muestra cada canción al momento y la música cambia
medio segundo después de la última pulsación. Lo mismo funciona en las radios que encuentras por el mapa.

Con una **emisora GTA** sonando, un toque de **R2** / **L2** salta a la siguiente canción dentro de la emisora (o
vuelve al inicio de la actual, y luego a la anterior). **Mantén R2 / L2** para pasar a la emisora GTA siguiente /
anterior (una emisora por pulsación: suelta y vuelve a mantener para la siguiente). Cada
emisora empieza «en directo», en la canción que estaría sonando en ese momento, como al sintonizar una radio de verdad.

Con una de **tus playlists de YouTube** sonando, mantener R2 / L2 funciona igual: pasa a la playlist siguiente /
anterior de tu cuenta, en el orden en que la página las muestra en *Mis playlists* (hace falta haber iniciado sesión).
Los mixes personales de YouTube no se pueden abrir desde la radio, así que se saltan. Marca las que quieras con el
botón de repetir de una playlist en *Mis playlists*: la rueda pasa solo por esas. Sin ninguna marcada, pasan por todas.

Con un **podcast** sonando, **R2** / **L2** pasan al episodio siguiente / anterior, y la rueda muestra la portada del
podcast, su nombre y el episodio.

<div align="center"><img src="docs/images/podcast-es.jpg" width="80%" alt="Un podcast en la rueda de radio: su portada, el episodio, aleatorio y L2 / R2"></div>

En la página web, la **línea de tiempo de la canción** muestra por dónde va; arrástrala para adelantar o retroceder. En
una emisora GTA abarca la canción que suena dentro de la emisora.

<div align="center"><img src="docs/images/web-es.jpg" width="66%" alt="Página de configuración">&nbsp;<img src="docs/images/web-phone-es.jpg" width="23%" alt="Página de configuración en el móvil"></div>

### Reproductor y controles en el teléfono iFruit

La app de iFruit es un complemento opcional con su propio instalador. La emisora, la rueda y la página web
funcionan por sí solas con `miami-ytradio.elf`.

Con [FruitBasket 0.2.9](https://github.com/hadobedo/FruitBasket/releases/tag/v0.2.9) y Miami YTRadio
en ejecución, envía `install-miami_ytradio.elf` una vez y vuelve a abrir el teléfono iFruit. Abre **Miami YTRadio**
desde la cuadrícula de apps. Verás el tema actual y su progreso. Usa los tres botones para volver a la canción
anterior, pausar o reanudar y avanzar a la siguiente. Ajusta el volumen con izquierda y derecha en su fila.
En la fila **−15 s / +15 s**, izquierda y derecha retroceden o avanzan dentro del tema.
Pulsa X en la fila de aleatorio para cambiarlo. Usa L1/R1 para cambiar de pestaña. En **Cola** puedes elegir un tema o
cambiar de página con izquierda y derecha en la primera fila. En **Web**, selecciona **Abrir controles** para abrir la
página de Miami en el navegador de PS5, con búsqueda, playlists y podcasts.

La app del teléfono comparte la emisora, la reproducción y los ajustes con la rueda de radio y la página web.
El servicio de reproducción lo proporciona Miami YTRadio v2.0 o posterior.

### Privacidad

- La sesión de YouTube se guarda **solo en la consola** (únicamente un token de renovación) y se renueva sola.
  *Cerrar sesión* la borra de la consola.
- La página nunca muestra el token. Cualquiera en tu red local puede abrirla y elegir qué suena, así que **nunca abras
  el puerto 9201 a Internet**.

## Solución de problemas

| Problema | Qué probar |
|---|---|
| No carga nada (búsqueda, playlists), o **Conectar con YouTube** dice «No se pudo pedir el código» | Tu lista de bloqueo DNS está bloqueando YouTube o Google: mira [No carga nada, o «No se pudo pedir el código»](#no-carga-nada-o-no-se-pudo-pedir-el-código-revisa-tu-lista-de-bloqueo-dns). |
| La emisora no aparece en la rueda | Comprueba la versión del juego (01.002.001). Sube a un vehículo y abre la rueda: la emisora es la **última**. Si hace falta, vuelve a enviar el payload. |
| La emisora no aparece, o el juego se cierra, al usar otros mods (generación de fotogramas, parches del Patch Manager) | Actualiza a Miami YTRadio **v1.0.5** o posterior y revisa la [tabla de compatibilidad](#compatibilidad-con-otros-mods-y-parches). |
| La canción cambia al cambiar de arma | Actualiza a la **v1.0.5** o posterior: los botones ahora solo funcionan en la rueda de radio. |
| La página no abre | Usa la dirección exacta de la notificación y comprueba que el móvil o el ordenador están en la misma red que la PS5. |
| «No se pudo reproducir la canción» | Prueba con otra canción. Si no suena ninguna, o el error dice `resolve`, revisa primero tu lista de bloqueo DNS: mira [No carga nada, o «No se pudo pedir el código»](#no-carga-nada-o-no-se-pudo-pedir-el-código-revisa-tu-lista-de-bloqueo-dns). Si no es eso, puede que YouTube haya cambiado algo por su parte. |
| Se desordenan las emisoras o los nombres | Si activaste el antiguo título en vivo (`live_label=1` en `/data/vi-ytm/radio/radio.txt`), cámbialo a `live_label=0` y reinicia el juego. Ya no hace falta. |

### No carga nada, o «No se pudo pedir el código»: revisa tu lista de bloqueo DNS

**Es el problema más habitual.** Si te pasa cualquiera de estas cosas, la consola no llega a YouTube o a Google:

- *Buscar*, *Podcasts* o *Mis playlists* se quedan vacías o cargando.
- Todas las canciones fallan con «No se pudo reproducir la canción» (a menudo con `resolve` en el error), también las
  emisoras GTA.
- Al pulsar **Conectar con YouTube** sale **«No se pudo pedir el código»**.
- No se ven las carátulas.

**Por qué pasa:** para mantener la consola lejos de PSN y de las actualizaciones, casi todas las instalaciones con
jailbreak bloquean dominios con una lista de bloqueo DNS: nanoDNS en la consola, Pi-hole, AdGuard Home o las listas
del router. Las reglas demasiado amplias, como un comodín sobre `google` o sobre `googleapis.com`, también bloquean
YouTube. La radio solo necesita estos dominios:

| Dominio (y todo lo que cuelga de él) | Qué falla si está bloqueado |
|---|---|
| `youtube.com` (`music.youtube.com`, `www.youtube.com`) | La búsqueda, las playlists, los podcasts, la lista de canciones |
| `googlevideo.com` | La música en sí: «No se pudo reproducir la canción» |
| `googleapis.com` (`oauth2.googleapis.com`) | Conectar tu cuenta: **«No se pudo pedir el código»** |
| `ytimg.com` · `ggpht.com` | Las carátulas |

**Cómo solucionarlo:**

1. Abre la lista de bloqueo que uses y busca cualquier regla que afecte a uno de estos dominios, sea una regla propia
   o un comodín (`*google*`, `*.googleapis.com`, `*youtube*`...).
   - **Pi-hole / AdGuard Home:** abre el registro de consultas, filtra por la dirección de tu PS5 y pon una canción (o
     pulsa **Conectar con YouTube**). Cada dominio de la tabla que aparezca como bloqueado: añádelo a la lista de permitidos.
   - **nanoDNS u otro DNS en la consola:** abre su configuración o lista de bloqueo (por ejemplo `nanodns.ini`) y quita
     o acota las reglas que los incluyan.
   - **Listas de bloqueo del router:** la misma comprobación.
2. **Deja bloqueado todo lo demás.** Permite solo los dominios de la tabla; no desactives la lista de bloqueo. Los
   servidores de actualización de Sony tienen que seguir bloqueados, o la consola podría actualizarse y perder el
   jailbreak. La radio nunca habla con Sony.
3. Vuelve a probar: pon una canción o pulsa otra vez **Conectar con YouTube**. Si sigue fallando, reinicia la consola y vuelve
   a enviar el payload (la consola puede recordar la respuesta bloqueada durante un rato).

Tu cuenta es opcional: si solo falla **Conectar con YouTube**, la búsqueda y los enlaces pegados siguen funcionando
mientras lo arreglas.

Desde la v2.1, la radio lo comprueba sola: la página de configuración y una notificación en el juego dicen qué dominios
están bloqueados.

Los registros están en `/data/vi-ytm/payload.log` (integración con el juego) y `/data/vi-ytm/radio.log` (YouTube y
reproducción). Si reportas un problema en un issue, adjunta los dos archivos e indica tu firmware y qué otros mods o
parches usas.

## Limitaciones conocidas

- Depende de cómo funciona YouTube hoy. Si YouTube cambia sus servicios, la búsqueda o la reproducción pueden dejar de
  funcionar hasta actualizar el código.
- Solo es compatible con una versión del juego, porque usa las direcciones de memoria de esa versión.
- De las playlists largas se cargan hasta unas 1500 canciones con cuenta (1000 sin ella). La música empieza con la
  primera página.
- Los mixes de artista de YouTube Music no se pueden cargar.
- Los directos y los vídeos de más de 20 minutos no salen en la búsqueda de canciones (los episodios de podcast suenan
  duren lo que duren).
- Sin cuenta, de un podcast largo puede que solo se carguen unos 100 de sus episodios más recientes (con cuenta, cientos). Los podcasts que YouTube Music toma de
  una fuente externa (RSS) pueden no sonar.
- Al reiniciar el payload se conserva la canción, pero empieza desde el principio.

## Compilar desde el código

Probado en macOS (Apple Silicon) con Homebrew. Necesitas:

- el [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk);
- las versiones para PS5 de curl y OpenSSL de [PacBrew](https://github.com/ps5-payload-dev/pacbrew-repo) (v0.40.2);
- el código de [FFmpeg 7.0.2](https://ffmpeg.org/releases/ffmpeg-7.0.2.tar.xz), compilado solo para audio con
  `tools/build-ffmpeg.sh`;
- LLVM y lld de Homebrew: `brew install llvm lld`.

```bash
PS5_PAYLOAD_SDK=/ruta/a/ps5-payload-sdk FFMPEG_SRC=/ruta/a/ffmpeg-7.0.2 FFMPEG_MIN=/ruta/a/ffmpeg-min bash tools/build-ffmpeg.sh
PS5_PAYLOAD_SDK=/ruta/a/ps5-payload-sdk RADIO_PORTS=/ruta/a/pacbrew FFMPEG_MIN=/ruta/a/ffmpeg-min bash tools/build.sh
# resultado: build/miami-ytradio.elf

bash tools/test-host.sh   # pruebas que se ejecutan en el ordenador
```

El funcionamiento interno está descrito en [docs/TECHNICAL.md](docs/TECHNICAL.md).

Para compilar la app opcional del teléfono iFruit, instala las dependencias de Python `Pillow` y `numpy`, y ejecuta

```sh
git submodule update --init phone/FruitBasket
make -C phone release
```

El instalador queda en `phone/build/install-miami_ytradio.elf`. La compilación usa el SDK de payloads
de PS5 indicado en `PS5_PAYLOAD_SDK` y la versión fijada del SDK de FruitBasket.

## Sobre este proyecto

> [!IMPORTANT]
> **Es un proyecto personal, hecho como hobby.** Lo hice por diversión, completamente con Claude (IA), a partir
> del trabajo de *Custom radio* del proyecto VI-Patch. Lo comparto **tal cual, sin garantías**,
> y **no puedo asegurar que lo vaya a seguir actualizando**. Una actualización del juego, del firmware o de YouTube
> puede romperlo en cualquier momento. Úsalo bajo tu responsabilidad y guarda la partida antes de probarlo.

> [!NOTE]
> **Probablemente no lo actualice muy seguido**, porque no tengo mucho tiempo. Los fallos e ideas son bienvenidos como
> *issues*, pero las respuestas y los arreglos dependen de ese tiempo.
>
> **Cualquiera es libre de modificarlo y crear versiones mejoradas**, siempre que **dé los créditos** a este proyecto
> (y al trabajo en el que se basa) y mantenga la licencia GPL-3.0.

## Créditos y licencia

Miami YTRadio se apoya en el trabajo de otras personas:

- el parche **Custom radio** de [VI-Patch](https://github.com/ZiZc3/VI-Patch), de ZiZc3 y sus colaboradores;
- el cliente de YouTube de [ytps5](https://github.com/haasele/ytps5), de BlackBearReloaded;
- el SDK y las librerías de la comunidad homebrew de PS5, y librerías libres como FFmpeg, curl, OpenSSL, yyjson y
  QR Code generator.

Detalles en [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Publicado bajo la licencia [GPL-3.0](LICENSE).

<sub>Proyecto no oficial hecho por un fan, sin relación ni respaldo de ninguna empresa. Todas las marcas pertenecen a sus
respectivos dueños.</sub>
