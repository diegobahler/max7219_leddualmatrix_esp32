
/*********************************************************************
 * WLEDMATRIX // CONTROL ROOM - textesp v1.2
 * ESP32 + 2 paneles independientes de 4x MAX7219 (FC16) = 8x32 c/u
 *
 * SECCIONES (para trabajar por partes):
 *   1  Librerias, pines y objetos de matriz
 *   2  WiFi, AP y preferencias
 *   3  Art-Net (2 universos independientes)
 *   4  Fecha y hora (NTP)
 *   5  Clima y dolar
 *   6  Datos a mostrar y lineas de mensajes
 *   7  Prototipos
 *   8  Render dual 8x64 y efectos
 *   9  Datos en pantalla y ciclo completo
 *   10 Servidor web (endpoints) -> el HTML vive en pagina_web.h
 *   11 Art-Net recepcion, WiFi, setup y loop
 *
 * La interfaz web esta en el archivo pagina_web.h (pestaña del IDE).
 *********************************************************************/

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 1/11 · LIBRERÍAS, PINES Y OBJETOS DE MATRIZ
// ═══════════════════════════════════════════════════════════════════
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <SPI.h>
#include <time.h>

#define HARDWARE_TYPE MD_MAX72XX::FC16_HW
#define MAX_DEVICES   4      // Matriz 1: 4 modulos (8x32)
#define MAX_DEVICES2  4      // Matriz 2: 4 modulos (8x32)
// Pinout por placa. Para ESP32-C3 SuperMini se usan GPIOs disponibles
// en el header y se evitan GPIO18/19 (USB) y pines de strapping.
#if defined(BOARD_ESP32C3_SUPERMINI)
  #define CLK_PIN     4      // Reloj compartido por ambas matrices
  #define DATA_PIN    6      // Datos compartido por ambas matrices
  #define CS_PIN      5      // CS matriz 1
  #define CS2_PIN     7      // CS matriz 2
#else
  #define CLK_PIN     18     // Reloj compartido por ambas matrices
  #define DATA_PIN    17     // Datos compartido por ambas matrices
  #define CS_PIN      16     // CS matriz 1
  #define CS2_PIN     4      // CS matriz 2 (ex HC-SR04, sensor eliminado)
#endif
#define ESPACIO_CHAR  2      // Columnas huecas entre caracteres
#define ANCHO_TOTAL   64     // 32 + 32 columnas combinadas

MD_Parola  P (HARDWARE_TYPE, DATA_PIN, CLK_PIN, CS_PIN,  MAX_DEVICES);
MD_Parola  P2(HARDWARE_TYPE, DATA_PIN, CLK_PIN, CS2_PIN, MAX_DEVICES2);
MD_MAX72XX *mx  = nullptr;   // Driver matriz 1
MD_MAX72XX *mx2 = nullptr;   // Driver matriz 2

int brilloUsuario = 1;       // Minimo por defecto (0..15)
int brilloArtNet  = 8;       // Media potencia mientras Art-Net controla

uint8_t bitFila[8];          // Calibracion bit/fila (se llena en setup)

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 2/11 · WIFI, AP Y PREFERENCIAS
// ═══════════════════════════════════════════════════════════════════
const char *AP_SSID = "ESPTEXT";
const char *AP_PASS = "wled1234";

Preferences prefs;
WebServer server(80);

String ssidGuardado;
String passGuardado;
String ipTexto;

bool modoAP = false;
bool internetDisponible = false;
bool reinicioPendiente = false;
unsigned long momentoReinicio = 0;
unsigned long momentoDesconexion = 0;

void iniciarAP();
void revisarConexionWiFi();
bool conectarWiFi();

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 3/11 · ART-NET (UDP 6454, 2 UNIVERSOS INDEPENDIENTES)
// Mapeo por columnas (horizontal):
//   canal 1..8   = columna 1 (de arriba a abajo)
//   canal 9..16  = columna 2 ... hasta canal 256 = columna 32.
// Cada canal: 0..127 apagado; 128..255 encendido.
// ═══════════════════════════════════════════════════════════════════
WiFiUDP artnetUDP;

#define ARTNET_CANALES 256
const uint16_t ARTNET_PUERTO = 6454;
const unsigned long ARTNET_TIMEOUT_MS = 2000;

bool artnetHabilitado = true;                    // Escucha por defecto
bool artnetEnControl[2] = {false, false};        // [0]=matriz1 [1]=matriz2
unsigned long ultimoPaqueteArtNet[2] = {0, 0};
uint8_t pixelesArtNet[2][ARTNET_CANALES];

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 4/11 · FECHA Y HORA (NTP, ARGENTINA GMT-3)
// ═══════════════════════════════════════════════════════════════════
const long GMT_OFFSET_SEC = -3 * 3600;
const int DAYLIGHT_OFFSET_SEC = 0;

const char *DIAS[]  = {"DOM","LUN","MAR","MIE","JUE","VIE","SAB"};
const char *MESES[] = {"ENE","FEB","MAR","ABR","MAY","JUN",
                       "JUL","AGO","SEP","OCT","NOV","DIC"};

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 5/11 · CLIMA (OPEN-METEO) Y DÓLAR (DOLARAPI)
// ═══════════════════════════════════════════════════════════════════
struct Provincia {
  const char *nombre;
  float lat;
  float lon;
};

Provincia PROVINCIAS[] = {
  {"Buenos Aires (CABA)", -34.6037, -58.3816},
  {"Buenos Aires (La Plata)", -34.9215, -57.9545},
  {"Catamarca", -28.4696, -65.7852},
  {"Chaco", -27.4514, -58.9867},
  {"Chubut", -43.3002, -65.1023},
  {"Cordoba", -31.4201, -64.1888},
  {"Corrientes", -27.4692, -58.8306},
  {"Entre Rios", -31.7333, -60.5297},
  {"Formosa", -26.1849, -58.1731},
  {"Jujuy", -24.1858, -65.2995},
  {"La Pampa", -36.6167, -64.2833},
  {"La Rioja", -29.4128, -66.8558},
  {"Mendoza", -32.8895, -68.8458},
  {"Misiones", -27.3668, -55.8968},
  {"Neuquen", -38.9518, -68.0591},
  {"Rio Negro", -40.8138, -63.0065},
  {"Salta", -24.7829, -65.4124},
  {"San Juan", -31.5375, -68.5464},
  {"San Luis", -33.2995, -66.3256},
  {"Santa Cruz", -51.6230, -69.2168},
  {"Santa Fe", -31.6333, -60.7000},
  {"Santiago del Estero", -27.7838, -64.2648},
  {"Tierra del Fuego", -54.8019, -68.3030},
  {"Tucuman", -26.8241, -65.2226}
};
const int CANT_PROVINCIAS = sizeof(PROVINCIAS) / sizeof(PROVINCIAS[0]);

int  provinciaSeleccionada = 0;
float temperaturaActual = -273.0;   // -273 = sin dato
float dolarBlueCompra = 0, dolarBlueVenta = 0;
float dolarOficialCompra = 0, dolarOficialVenta = 0;

unsigned long ultimaActualizacionDatos = 0;

// ---------- BITCOIN (Coinbase, precio spot en USD) ----------
float btcPrecioUSD = 0;              // 0 = sin dato
unsigned long ultimoIntentoBitcoin = 0;

bool obtenerBitcoin() {
  ultimoIntentoBitcoin = millis();
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure cliente;
  cliente.setInsecure();             // Igual que las consultas a dolarapi
  HTTPClient http;
  http.setTimeout(2000);

  if (!http.begin(cliente, "https://api.coinbase.com/v2/prices/BTC-USD/spot")) return false;

  bool exito = false;
  if (http.GET() == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, http.getString())) {
      // Coinbase devuelve el monto como TEXTO: {"data":{"amount":"109354.02"}}
      const char *monto = doc["data"]["amount"] | "0";
      float v = strtof(monto, nullptr);
      if (v > 0) { btcPrecioUSD = v; exito = true; }
    }
  }
  http.end();
  return exito;
}

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 6/11 · DATOS A MOSTRAR Y LÍNEAS DE MENSAJES
// (sin efecto/icono/posición por línea: el efecto es SIEMPRE
//  aleatorio; solo se configura texto y velocidad)
// ═══════════════════════════════════════════════════════════════════
bool mostrarHoraActiva = true;
bool mostrarFechaActiva = true;
bool mostrarTemperaturaActiva = true;
bool mostrarDolarActiva = true;
bool cuentaRegresivaActiva = false;
bool mostrarBitcoinActiva = false;   // Bitcoin en el ciclo de datos
bool mostrarIPActiva = true;         // Mostrar la IP en el ciclo
int  cuentaRegresivaValor = 60;   // Segundos iniciales del conteo

#define MAX_LINEAS 10
String lineasTexto[MAX_LINEAS];
int    lineasVelocidad[MAX_LINEAS];
int    totalLineas = 0;
String ultimoEfectoPorLinea[MAX_LINEAS];   // Evita repetir efecto seguido

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 7/11 · PROTOTIPOS (evita errores de "not declared")
// ═══════════════════════════════════════════════════════════════════
void servicioFondo();
void esperarAtendiendo(unsigned int ms);
bool artnetOcupado();
void revisarArtNet();
void aplicarArtNet(int matrizIdx, int canales);
void cambiarBrilloMatriz(int matrizIdx, int brillo);
void limpiarMatrizCompleta();
void escribirColumna(int c, uint8_t valor);
void mostrarBuffer(const uint8_t *frame);
int  anchoCaracter(char ch, uint8_t *cols);
int  renderizarTexto64(const String &texto, uint8_t *buffer);
void mostrarCentrado(const uint8_t *buffer, int ancho);
bool textoEntra64(const String &texto);
void mostrarEstatico(const String &texto);
void mostrarRebote(const String &texto, int velocidad);
String horaTexto();
String fechaTexto();
void mostrarTextoDatos(const String &texto, unsigned long duracionMs);
void mostrarIP();
void mostrarHora();
void mostrarFecha();
void mostrarTemperatura();
void mostrarDolarBlue();
void mostrarBitcoin();
bool obtenerBitcoin();
void mostrarCuentaRegresiva();
String elegirEfecto(int indiceLinea);
void reproducirTextoConEfecto(const String &texto, const String &efecto, int velocidad);
void reproducirLineas();
void reproducirCicloCompleto();
void efectoParpadeo(const String &texto, int velocidad);
void efectoStrobo(const String &texto, int velocidad);
void efectoAscii(const String &texto, int velocidad);
void efectoScanHorizontal(const String &texto, int velocidad);
void efectoWipe(const String &texto, int velocidad);
void efectoCrecer(const String &texto, bool haciaArriba, int velocidad);
// void efectoDissolve(const String &texto, int velocidad);
void actualizarDatos();
bool obtenerDolar(const String &url, float &compra, float &venta);
bool obtenerClima();
void configurarServidor();
void manejarRaiz();
void manejarEstado();
void manejarLineasGET();
void manejarLineasPOST();
void manejarDatosPOST();
void manejarWifiPOST();
void manejarArtNetPOST();

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 8/11 · RENDERIZADO 8x64 Y EFECTOS (vive en efectos_matriz.h)
// ═══════════════════════════════════════════════════════════════════
#include "efectos_matriz.h"

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 9/11 · DATOS EN PANTALLA Y CICLO COMPLETO
// ═══════════════════════════════════════════════════════════════════
String horaTexto() {
  time_t ahora = time(nullptr);
  struct tm *t = localtime(&ahora);
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
  return String(buf);
}

String fechaTexto() {
  time_t ahora = time(nullptr);
  struct tm *t = localtime(&ahora);
  char buf[16];
  snprintf(buf, sizeof(buf), "%s %02d %s",
           DIAS[t->tm_wday], t->tm_mday, MESES[t->tm_mon]);
  return String(buf);
}

void mostrarTextoDatos(const String &texto, unsigned long duracionMs) {
  limpiarMatrizCompleta();
  if (textoEntra64(texto)) {
    uint8_t buffer[ANCHO_TOTAL];
    int ancho = renderizarTexto64(texto, buffer);
    mostrarCentrado(buffer, ancho);
    esperarAtendiendo(duracionMs);
  } else {
    mostrarRebote(texto, 70);   // Texto largo: 2 pasadas de scroll
  }
  limpiarMatrizCompleta();
}

void mostrarIP() {
  String ip = modoAP ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  mostrarTextoDatos(String("IP ") + ip, 4000);
}

void mostrarHora()        { mostrarTextoDatos(horaTexto(), 5000); }
void mostrarFecha()       { mostrarTextoDatos(fechaTexto(), 5000); }

void mostrarTemperatura() {
  String t = (temperaturaActual > -100)
    ? String(temperaturaActual, 1) + "C" : String("S/D");
  mostrarTextoDatos(t, 5000);
}

void mostrarDolarBlue() {
  if (dolarBlueCompra > 0 && dolarBlueVenta > 0) {
    mostrarTextoDatos(
      String("DolarB ") + String((int)dolarBlueCompra) + "/" + String((int)dolarBlueVenta),
      5000
    );
  }
}

void mostrarBitcoin() {
  if (btcPrecioUSD > 0) {
    mostrarTextoDatos("BTC $" + String((int)btcPrecioUSD), 5000);
  }
}

void mostrarCuentaRegresiva() {
  for (int restante = cuentaRegresivaValor; restante > 0; restante--) {
    if (artnetOcupado()) return;
    mostrarTextoDatos(String(restante), 1000);
  }
  cuentaRegresivaActiva = false;   // El conteo termino: se destilda solo en la web
  if (!artnetOcupado()) efectoStrobo("FIN", 80);
}

String elegirEfecto(int indiceLinea) {
  const char *opciones[] = {"scroll", "parpadeo", "strobo", "ascii",
                            "scan", "wipe", "arriba", "abajo", "disuelve"};
  const int CANT = 9;
  String elegido;
  do {
    elegido = opciones[random(CANT)];
  } while (elegido == ultimoEfectoPorLinea[indiceLinea]);
  ultimoEfectoPorLinea[indiceLinea] = elegido;
  return elegido;
}

void reproducirTextoConEfecto(const String &texto, const String &efecto, int velocidad) {
  if (efecto == "parpadeo")      efectoParpadeo(texto, velocidad);
  else if (efecto == "strobo")   efectoStrobo(texto, velocidad);
  else if (efecto == "ascii")    efectoAscii(texto, velocidad);
  else if (efecto == "scan")     efectoScanHorizontal(texto, velocidad);
  else if (efecto == "wipe")     efectoWipe(texto, velocidad);
  else if (efecto == "arriba")   efectoCrecer(texto, true, velocidad);
  else if (efecto == "abajo")    efectoCrecer(texto, false, velocidad);
  else if (efecto == "disuelve") efectoDissolve(texto, velocidad);
  else mostrarRebote(texto, velocidad);   // "scroll": 2 pasadas izq->der
}

void reproducirLineas() {
  for (int i = 0; i < totalLineas; i++) {
    if (artnetOcupado()) return;
    if (lineasTexto[i].length() == 0) continue;
    String efecto = elegirEfecto(i);
    reproducirTextoConEfecto(lineasTexto[i], efecto, lineasVelocidad[i]);
  }
}

void reproducirCicloCompleto() {
  if (artnetOcupado()) return;

  // Sin internet: solo IP (para configurar) + lineas + conteo.
  if (!internetDisponible) {
    mostrarIP();
    if (artnetOcupado()) return;
    if (cuentaRegresivaActiva) mostrarCuentaRegresiva();
    if (artnetOcupado()) return;
    reproducirLineas();
    return;
  }

  if (mostrarHoraActiva)        { mostrarHora();        if (artnetOcupado()) return; }
  if (mostrarFechaActiva)       { mostrarFecha();       if (artnetOcupado()) return; }
  if (mostrarTemperaturaActiva) { mostrarTemperatura(); if (artnetOcupado()) return; }
  if (mostrarDolarActiva)       { mostrarDolarBlue();   if (artnetOcupado()) return; }
  if (cuentaRegresivaActiva)    { mostrarCuentaRegresiva(); if (artnetOcupado()) return; }

  if (totalLineas == 0) { mostrarIP(); return; }

  reproducirLineas();   // UN solo ciclo de mensajes por vuelta
}

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 10/11 · SERVIDOR WEB (ENDPOINTS)
// La interfaz (HTML/CSS/JS) vive en pagina_web.h -> pestaña del IDE.
// ═══════════════════════════════════════════════════════════════════
#include "pagina_web.h"

void manejarRaiz() {
  server.send(200, "text/html", INDEX_HTML);
}

void manejarEstado() {
  DynamicJsonDocument doc(2048);
  doc["ssid"] = (WiFi.status() == WL_CONNECTED)
    ? ssidGuardado
    : (modoAP ? String(AP_SSID) : String("(sin red)"));
  doc["ip"] = ipTexto;
  doc["modo"] = modoAP ? "AP" : "STA";
  doc["rssi"] = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0;
  doc["internet"] = internetDisponible;
  doc["hora"] = horaTexto();
  doc["fecha"] = fechaTexto();
  if (temperaturaActual > -100) doc["temp"] = temperaturaActual; else doc["temp"] = nullptr;
  doc["ciudad"] = PROVINCIAS[provinciaSeleccionada].nombre;
  doc["dofC"] = (int)dolarOficialCompra;
  doc["dofV"] = (int)dolarOficialVenta;
  doc["dblC"] = (int)dolarBlueCompra;
  doc["dblV"] = (int)dolarBlueVenta;
  doc["brillo"] = brilloUsuario;
  doc["artnet"] = artnetHabilitado;
  doc["a0"] = artnetEnControl[0];
  doc["a1"] = artnetEnControl[1];
  doc["mHora"] = mostrarHoraActiva;
  doc["mFecha"] = mostrarFechaActiva;
  doc["mClima"] = mostrarTemperaturaActiva;
  doc["mDolar"] = mostrarDolarActiva;
  doc["mBtc"] = mostrarBitcoinActiva;
  doc["mIP"]  = mostrarIPActiva;
  doc["mCuenta"] = cuentaRegresivaActiva;
  doc["cuentaValor"] = cuentaRegresivaValor;
  doc["provincia"] = provinciaSeleccionada;
  String salida;
  serializeJson(doc, salida);
  server.send(200, "application/json", salida);
}

void manejarLineasGET() {
  DynamicJsonDocument doc(4096);
  JsonArray arr = doc.createNestedArray("lineas");
  for (int i = 0; i < totalLineas; i++) {
    JsonObject o = arr.createNestedObject();
    o["t"] = lineasTexto[i];
    o["v"] = lineasVelocidad[i];
  }
  String salida;
  serializeJson(doc, salida);
  server.send(200, "application/json", salida);
}

void manejarLineasPOST() {
  DynamicJsonDocument doc(6144);
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  totalLineas = 0;
  for (JsonObject o : doc["lineas"].as<JsonArray>()) {
    if (totalLineas >= MAX_LINEAS) break;
    lineasTexto[totalLineas] = o["t"].as<String>();
    int v = o["v"] | 60;
    if (v < 1) v = 1;
    if (v > 100) v = 100;
    lineasVelocidad[totalLineas] = v;
    totalLineas++;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void manejarDatosPOST() {
  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  mostrarHoraActiva        = doc["hora"] | false;
  mostrarFechaActiva       = doc["fecha"] | false;
  mostrarTemperaturaActiva = doc["clima"] | false;
  mostrarDolarActiva       = doc["dolar"] | false;
  mostrarBitcoinActiva     = doc["btc"] | false;
  mostrarIPActiva          = doc["ip"] | true;
  cuentaRegresivaActiva    = doc["cuenta"] | false;
  cuentaRegresivaValor     = doc["cuentaValor"] | 60;
  provinciaSeleccionada    = doc["provincia"] | 0;
  if (provinciaSeleccionada < 0 || provinciaSeleccionada >= CANT_PROVINCIAS) provinciaSeleccionada = 0;

  int nuevoBrillo = doc["brillo"] | brilloUsuario;
  if (nuevoBrillo < 1) nuevoBrillo = 1;
  if (nuevoBrillo > 15) nuevoBrillo = 15;
  brilloUsuario = nuevoBrillo;
  if (!artnetEnControl[0]) P.setIntensity(brilloUsuario);
  if (!artnetEnControl[1]) P2.setIntensity(brilloUsuario);

  server.send(200, "application/json", "{\"ok\":true}");
}

void manejarWifiPOST() {
  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  ssidGuardado = doc["ssid"].as<String>();
  passGuardado = doc["pass"].as<String>();

  prefs.begin("wificonf", false);
  prefs.putString("ssid", ssidGuardado);
  prefs.putString("pass", passGuardado);
  prefs.end();

  reinicioPendiente = true;
  momentoReinicio = millis();
  server.send(200, "application/json", "{\"ok\":true}");
}

void manejarArtNetPOST() {
  DynamicJsonDocument doc(256);
  if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  artnetHabilitado = doc["habilitado"] | true;
  if (!artnetHabilitado) {
    for (int i = 0; i < 2; i++) {
      artnetEnControl[i] = false;
      cambiarBrilloMatriz(i, brilloUsuario);
    }
    limpiarMatrizCompleta();
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void configurarServidor() {
  server.on("/", manejarRaiz);
  server.on("/estado", HTTP_GET, manejarEstado);
  server.on("/lineas", HTTP_GET, manejarLineasGET);
  server.on("/lineas", HTTP_POST, manejarLineasPOST);
  server.on("/datos", HTTP_POST, manejarDatosPOST);
  server.on("/wifi", HTTP_POST, manejarWifiPOST);
  server.on("/artnet", HTTP_POST, manejarArtNetPOST);
  server.onNotFound(manejarRaiz);
}

// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 11/11 · ART-NET (RECEPCIÓN), WIFI, DATOS, SETUP Y LOOP
// ═══════════════════════════════════════════════════════════════════
void cambiarBrilloMatriz(int matrizIdx, int brillo) {
  if (matrizIdx == 0) P.setIntensity(brillo);
  else                P2.setIntensity(brillo);
}

void aplicarArtNet(int matrizIdx, int canales) {
  MD_MAX72XX *m = (matrizIdx == 0) ? mx : mx2;
  m->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  for (int canal = 0; canal < canales; canal++) {
    int col  = canal / 8;
    int fila = canal % 8;
    bool encendido = pixelesArtNet[matrizIdx][canal] >= 128;

    // Si es la Matriz 2, invertimos coordenadas por el giro de 180°
    if (matrizIdx == 1) {
      col  = 31 - col;
      fila = 7 - fila;
    }

    m->setPoint(fila, col, encendido);
  }
  m->update();
}

void revisarArtNet() {
  if (!artnetHabilitado) return;

  int tam = artnetUDP.parsePacket();
  if (tam > 0) {
    uint8_t paquete[640];
    int leidos = artnetUDP.read(paquete, sizeof(paquete));

    if (leidos > 18 && memcmp(paquete, "Art-Net\0", 8) == 0) {
      uint16_t opcode = paquete[8] | (paquete[9] << 8);
      if (opcode == 0x5000) {  // OpOutput / OpDmx
        uint16_t universo = paquete[14] | (paquete[15] << 8);
        uint16_t longitud = (paquete[16] << 8) | paquete[17];

        // Matriz 1 = universo 0 | Matriz 2 = universo 1 (independiente)
        int matrizIdx = -1;
        if (universo == 0) matrizIdx = 0;
        else if (universo == 1) matrizIdx = 1;

        if (matrizIdx >= 0) {
          int canales = longitud > ARTNET_CANALES ? ARTNET_CANALES : longitud;
          memcpy(pixelesArtNet[matrizIdx], paquete + 18, canales);
          aplicarArtNet(matrizIdx, canales);
          ultimoPaqueteArtNet[matrizIdx] = millis();

          if (!artnetEnControl[matrizIdx]) {
            artnetEnControl[matrizIdx] = true;
            cambiarBrilloMatriz(matrizIdx, brilloArtNet);  // Media potencia
          }
        }
      }
    }
  }

  // Timeout por matriz: vuelve al ciclo normal y restaura brillo.
  for (int i = 0; i < 2; i++) {
    if (artnetEnControl[i] && millis() - ultimoPaqueteArtNet[i] > ARTNET_TIMEOUT_MS) {
      artnetEnControl[i] = false;
      cambiarBrilloMatriz(i, brilloUsuario);
      limpiarMatrizCompleta();
    }
  }
}

bool obtenerDolar(const String &url, float &compra, float &venta) {
  WiFiClientSecure cliente;
  cliente.setInsecure();
  HTTPClient http;
  http.begin(cliente, url);
  http.setTimeout(5000);
  int codigo = http.GET();
  bool ok = false;
  if (codigo == 200) {
    DynamicJsonDocument doc(2048);
    if (deserializeJson(doc, http.getString()) == DeserializationError::Ok) {
      compra = doc["compra"] | 0.0f;
      venta  = doc["venta"] | 0.0f;
      ok = (venta > 0);
    }
  }
  http.end();
  return ok;
}

bool obtenerClima() {
  Provincia &p = PROVINCIAS[provinciaSeleccionada];
  String url = "https://api.open-meteo.com/v1/forecast?latitude=" +
               String(p.lat, 4) + "&longitude=" + String(p.lon, 4) +
               "&current=temperature_2m";
  WiFiClientSecure cliente;
  cliente.setInsecure();
  HTTPClient http;
  http.begin(cliente, url);
  http.setTimeout(5000);
  int codigo = http.GET();
  bool ok = false;
  if (codigo == 200) {
    DynamicJsonDocument doc(2048);
    if (deserializeJson(doc, http.getString()) == DeserializationError::Ok) {
      temperaturaActual = doc["current"]["temperature_2m"] | -273.0f;
      ok = (temperaturaActual > -100);
    }
  }
  http.end();
  return ok;
}

void actualizarDatos() {
  if (WiFi.status() != WL_CONNECTED) {
    internetDisponible = false;
    return;
  }
  bool ok = false;
  if (obtenerDolar("https://dolarapi.com/v1/dolares/blue", dolarBlueCompra, dolarBlueVenta)) ok = true;
  if (obtenerDolar("https://dolarapi.com/v1/dolares/oficial", dolarOficialCompra, dolarOficialVenta)) ok = true;
  if (obtenerClima()) ok = true;
  if (obtenerBitcoin()) ok = true;
  internetDisponible = ok;
}

bool conectarWiFi() {
  if (ssidGuardado.length() == 0) return false;
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssidGuardado.c_str(), passGuardado.c_str());

  for (int intento = 1; intento <= 3; intento++) {
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) delay(100);
    if (WiFi.status() == WL_CONNECTED) {
      ipTexto = WiFi.localIP().toString();
      return true;
    }
    WiFi.disconnect();
    delay(400);
    WiFi.begin(ssidGuardado.c_str(), passGuardado.c_str());
  }
  return false;
}

void iniciarAP() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  modoAP = true;
  ipTexto = WiFi.softAPIP().toString();
  internetDisponible = false;
}

void revisarConexionWiFi() {
  static unsigned long ultimoChequeo = 0;
  if (millis() - ultimoChequeo < 5000) return;
  ultimoChequeo = millis();

  if (modoAP) return;

  if (WiFi.status() != WL_CONNECTED) {
    if (momentoDesconexion == 0) momentoDesconexion = millis();
    if (millis() - momentoDesconexion > 20000) {
      iniciarAP();   // Red perdida: activa el AP propio
    }
  } else {
    momentoDesconexion = 0;
    ipTexto = WiFi.localIP().toString();
  }
}

void servicioFondo() {
  server.handleClient();
  revisarArtNet();
  revisarConexionWiFi();
  if (reinicioPendiente && millis() - momentoReinicio > 3000) {
    ESP.restart();
  }
}

void setup() {
  Serial.begin(115200);

  P.begin();
  P2.begin();
  P.displayShutdown(false);    // Asegura paneles encendidos
  P2.displayShutdown(false);
  mx  = P.getGraphicObject();
  mx2 = P2.getGraphicObject();

  // Toda escritura va al buffer; update() la lleva al hardware
  // (evita parpadeos y caracteres residuales).
  mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  mx2->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);

  // Calibracion fila->bit: funciona con cualquier orientacion de panel.
  for (int r = 0; r < 8; r++) {
    mx->clear();
    mx->setPoint(r, 0, true);
    bitFila[r] = mx->getColumn(0);
  }
  mx->clear();

  P.setIntensity(brilloUsuario);    // Minimo por defecto
  P2.setIntensity(brilloUsuario);
  limpiarMatrizCompleta();

  randomSeed(esp_random());

  prefs.begin("wificonf", false);
  ssidGuardado = prefs.getString("ssid", "");
  passGuardado = prefs.getString("pass", "");
  prefs.end();

  bool conectado = conectarWiFi();
  if (!conectado) iniciarAP();

  if (conectado) {
    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, "pool.ntp.org", "time.nist.gov");
    unsigned long t0 = millis();
    while (time(nullptr) < 1000000000 && millis() - t0 < 6000) delay(100);
  }

  configurarServidor();
  server.begin();

  artnetUDP.begin(ARTNET_PUERTO);

  actualizarDatos();
  ultimaActualizacionDatos = millis();
}

void loop() {
  servicioFondo();

  // Actualiza dolar/clima cada 60 segundos.
  if (millis() - ultimaActualizacionDatos > 60000UL) {
    ultimaActualizacionDatos = millis();
    actualizarDatos();
  }

  // Art-Net tiene prioridad: mientras controle una matriz, el ciclo
  // normal queda en pausa (los pixeles se aplican en revisarArtNet()).
  if (!artnetOcupado()) {
    reproducirCicloCompleto();
  }
}