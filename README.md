# WLEDMATRIX // Control Room

Firmware para ESP32 con dos paneles independientes MAX7219 tipo FC-16, cuatro módulos 8×8 por panel (8×32 cada uno), combinados como un lienzo lógico 8×64.

## Funciones

- Panel web de configuración servido por el ESP32 (`/`, `/estado`, `/lineas`, `/datos`, `/wifi`, `/artnet`).
- Mensajes con efectos visuales y velocidad configurable.
- Hora/fecha NTP (UTC−3), temperatura Open-Meteo, cotizaciones DolarAPI y precio spot de Bitcoin vía Coinbase.
- Art-Net sobre UDP 6454: universo 0 para el panel 1 y universo 1 para el panel 2.
- Guarda SSID y contraseña Wi-Fi en Preferences; si no conecta, inicia un punto de acceso.

## Hardware y pines

Cada panel usa cuatro módulos encadenados y se configura como `FC16_HW`. El segundo panel se trata como girado 180° en el renderizado. Verificá alimentación, orientación y conexiones de tu módulo antes de energizarlo. Usá una fuente adecuada para los paneles y masa común con el ESP32.

| Señal | ESP32 clásico | ESP32-C3 SuperMini (perfil de prueba) |
| --- | ---: | ---: |
| CLK compartido | GPIO 18 | GPIO 4 |
| DIN compartido | GPIO 17 | GPIO 6 |
| CS panel 1 | GPIO 16 | GPIO 5 |
| CS panel 2 | GPIO 4 | GPIO 7 |

El perfil C3 evita GPIO18/19 (USB) y los pines de strapping habituales. Confirmá las etiquetas GPIO de tu revisión de SuperMini; el firmware no verifica el cableado. Algunas placas MAX7219 no reconocen de forma fiable señales de 3,3 V: si hay fallos de comunicación, probá un adaptador de nivel lógico.

## Compilar y cargar

Requiere PlatformIO. Desde la raíz del repositorio:

```sh
pio run
pio run --target upload
pio device monitor
```

La configuración de placa está en `platformio.ini` (framework Arduino). Para ESP32 clásico: `pio run -e esp32dev`; para ESP32-C3 SuperMini: `pio run -e esp32-c3-supermini`. Para cargar el perfil C3: `pio run -e esp32-c3-supermini --target upload`. Dependencias: MD_Parola, MD_MAX72XX y ArduinoJson.

## Archivos

- `src/main.cpp`: firmware principal (recibido como `matrizdual_textexp_v2.ino`).
- `src/efectos_matriz.h`: renderizado y efectos de matriz.
- `src/pagina_web.h`: interfaz HTML/CSS/JavaScript incrustada.

Antes de usarlo fuera de una red de prueba, cambiá la clave predeterminada del punto de acceso en el firmware. El build y el hardware todavía requieren verificación local.
