// ═══════════════════════════════════════════════════════════════════
// SECCIÓN 8/11 · RENDERIZADO 8x64 Y EFECTOS  (archivo: efectos_matriz.h)
//
// AUTOCONTENIDO: declara con `extern` las variables que viven en el
// .ino principal, por lo que puede incluirse sin depender del orden
// siempre que este despues de los #define y objetos de matriz.
// REGLA DE INCLUSION: colocar este #include despues de la SECCION 7
// (prototipos), en el lugar de la vieja SECCION 8.
//
// Comportamiento actual:
//  - Scroll de mensajes: UNA pasada, de DERECHA a IZQUIERDA.
//  - Correccion de espejo activable con CORREGIR_ESPEJO.
// ═══════════════════════════════════════════════════════════════════
#include <Arduino.h>
#include <MD_MAX72xx.h>
#include <MD_Parola.h>

// --- Variables definidas en el .ino principal (SECCIONES 1 y 3) ---
extern MD_MAX72XX *mx;              // Driver matriz 1 (universo 0)
extern MD_MAX72XX *mx2;             // Driver matriz 2 (universo 1)
extern uint8_t     bitFila[8];      // Calibracion bit/fila
extern bool        artnetEnControl[2];
void servicioFondo();               // Definida en SECCION 11

// --- Fallbacks por si el .ino aun no definio estos macros ---
#ifndef ESPACIO_CHAR
#define ESPACIO_CHAR 2
#endif
#ifndef ANCHO_TOTAL
#define ANCHO_TOTAL 64
#endif

#define MAX_RENDER 1024   // Maximo de columnas de un mensaje en scroll

// ───────────────────────────────────────────────────────────────────
// 8.1 · INFRAESTRUCTURA DE BLOQUEO Y ACCESO AL HARDWARE
// ───────────────────────────────────────────────────────────────────

// Espera ms atendiendo la web y Art-Net para no perder paquetes.
void esperarAtendiendo(unsigned int ms) {
  unsigned long inicio = millis();
  while (millis() - inicio < ms) {
    servicioFondo();
    delay(2);
  }
}

// Verdadero si alguna matriz esta bajo control de Art-Net.
bool artnetOcupado() {
  return artnetEnControl[0] || artnetEnControl[1];
}
// Invierte los 8 bits de un byte para compensar el giro vertical de 180°
uint8_t invertirBits(uint8_t b) {
  b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
  b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
  b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
  return b;
}

// Escribe una columna del cartel completo 8x64 (0-31 matriz 1,
// 32-63 matriz 2).
void escribirColumna(int c, uint8_t valor) {
  if (c < 32) {
    mx->setColumn(c, valor);        // Matriz 1 (normal)
  } else {
    int colInvertida = 31 - (c - 32);         // Espejo horizontal (0..31 invertido)
    uint8_t valorInvertido = invertirBits(valor); // Espejo vertical (bits invertidos)
    mx2->setColumn(colInvertida, valorInvertido);  // Matriz 2 rotada 180°
  }
}

void limpiarMatrizCompleta() {
  mx->clear();
  mx2->clear();
  mx->update();
  mx2->update();
}

// Vuelca un frame de 64 columnas al hardware con actualizacion atomica.
void mostrarBuffer(const uint8_t *frame) {
  mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  mx2->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  for (int c = 0; c < ANCHO_TOTAL; c++) escribirColumna(c, frame[c]);
  mx->update();
  mx2->update();
}

// ───────────────────────────────────────────────────────────────────
// 8.2 · FUENTE Y RENDERIZADO DE TEXTO
// ───────────────────────────────────────────────────────────────────

// Decodifica UTF-8 de 2 bytes al codigo Latin-1 que trae la fuente
// de la libreria (á=0xE1, ñ=0xF1, °=0xB0, ¡=0xA1, etc).
int codigoCaracter(const String &texto, unsigned int i, unsigned int &avance) {
  uint8_t c = (uint8_t)texto[i];
  avance = 1;
  if (c == 0xC3 || c == 0xC2) {
    if (i + 1 < texto.length()) {
      uint8_t c2 = (uint8_t)texto[i + 1];
      if (c == 0xC3 && c2 >= 0x80 && c2 <= 0xBF) { avance = 2; return 0xC0 + (c2 - 0x80); }
      if (c == 0xC2 && c2 >= 0xA0 && c2 <= 0xBF) { avance = 2; return c2; }
    }
  }
  return c;
}

// Devuelve el ancho del caracter y copia a cols[] sus columnas de
// fuente, donde cols[0] es el borde IZQUIERDO visual del glifo.
// Usa getChar(): no dibuja nada en el buffer del display.
int anchoCaracter(char ch, uint8_t *cols) {
  uint8_t buf[10];
  int ancho = mx->getChar((uint8_t)ch, sizeof(buf), buf);
  if (ancho <= 0) { cols[0] = 0; return 1; }   // caracter inexistente
  if (ancho > 8) ancho = 8;
  for (int i = 0; i < ancho; i++) cols[i] = buf[i];
  return ancho;
}

// Invierte el orden de las columnas de un buffer ya renderizado.
void invertirBuffer(uint8_t *b, int n) {
  for (int i = 0; i < n / 2; i++) {
    uint8_t t = b[i];
    b[i] = b[n - 1 - i];
    b[n - 1 - i] = t;
  }
}

// Correccion de espejo: el origen del buffer de la libreria esta en el
// borde visual DERECHO (las columnas crecen hacia la izquierda), por lo
// que el render directo sale espejado. Invertir las columnas del buffer
// lo compensa para todo el sistema (scroll, centrado y efectos).
// Si cambiara el tipo de modulo o el sentido de la cadena y el texto
// volviera a verse espejado, basta con poner este define en 0.
#define CORREGIR_ESPEJO 1

// Renderiza el texto en un buffer de columnas ya compensado (legible).
// Devuelve el ancho usado, truncado a maxCol si el texto es mas largo.
int renderizarTexto(const String &texto, uint8_t *buffer, int maxCol) {
  for (int i = 0; i < maxCol; i++) buffer[i] = 0;
  int col = 0;
  unsigned int i = 0;

  while (i < texto.length()) {
    unsigned int avance;
    int cod = codigoCaracter(texto, i, avance);
    uint8_t cols[8];
    int ancho = anchoCaracter((char)cod, cols);

    bool sinLugar = false;
    for (int j = 0; j < ancho && !sinLugar; j++) {
      if (col >= maxCol) sinLugar = true; else buffer[col++] = cols[j];
    }
    for (int j = 0; j < ESPACIO_CHAR && !sinLugar; j++) {
      if (col >= maxCol) sinLugar = true; else buffer[col++] = 0;
    }
    if (sinLugar) break;
    i += avance;
  }

#if CORREGIR_ESPEJO
  invertirBuffer(buffer, col);
#endif
  return col;
}

int renderizarTexto64(const String &texto, uint8_t *buffer) {
  return renderizarTexto(texto, buffer, ANCHO_TOTAL);
}

// Mide el ancho real del texto sin renderizarlo.
int medirTexto(const String &texto) {
  int total = 0;
  unsigned int i = 0;
  while (i < texto.length()) {
    unsigned int avance;
    int cod = codigoCaracter(texto, i, avance);
    uint8_t cols[8];
    total += anchoCaracter((char)cod, cols) + ESPACIO_CHAR;
    i += avance;
    if (total > 2048) break;
  }
  return (total > 0) ? total - ESPACIO_CHAR : 0;
}

// ───────────────────────────────────────────────────────────────────
// 8.3 · PRESENTACION ESTATICA Y SCROLL
// ───────────────────────────────────────────────────────────────────

void mostrarCentrado(const uint8_t *buffer, int ancho) {
  uint8_t frame[ANCHO_TOTAL];
  int off = (ANCHO_TOTAL - ancho) / 2;
  for (int c = 0; c < ANCHO_TOTAL; c++) frame[c] = 0;
  for (int i = 0; i < ancho; i++) frame[off + i] = buffer[i];
  mostrarBuffer(frame);
}

bool textoEntra64(const String &texto) {
  return medirTexto(texto) <= ANCHO_TOTAL;
}

void mostrarEstatico(const String &texto) {
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);
  if (ancho <= ANCHO_TOTAL) mostrarCentrado(buffer, ancho);
}

// Scroll del mensaje: UNA sola pasada de DERECHA a IZQUIERDA. El offset
// asciende para que el texto entre por el borde derecho visual, cruce
// el cartel y salga por el borde izquierdo.
void mostrarRebote(const String &texto, int velocidad) {
  uint8_t buffer[MAX_RENDER];
  int ancho = renderizarTexto(texto, buffer, MAX_RENDER);
  int pasoMs = constrain(110 - velocidad, 10, 100);

  for (int offset = -ancho; offset <= ANCHO_TOTAL; offset++) {
    if (artnetOcupado()) return;

    uint8_t frame[ANCHO_TOTAL];
    for (int c = 0; c < ANCHO_TOTAL; c++) {
      int i = c - offset;
      frame[c] = (i >= 0 && i < ancho) ? buffer[i] : 0;
    }
    mostrarBuffer(frame);
    esperarAtendiendo(pasoMs);
  }
  limpiarMatrizCompleta();
}

// ───────────────────────────────────────────────────────────────────
// 8.4 · EFECTOS (se eligen al azar en el ciclo de mensajes)
// ───────────────────────────────────────────────────────────────────

void efectoParpadeo(const String &texto, int velocidad) {
  if (!textoEntra64(texto)) { mostrarRebote(texto, velocidad); return; }
  int retardo = constrain(200 - velocidad, 60, 200);
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);

  for (int i = 0; i < 5 && !artnetOcupado(); i++) {
    mostrarCentrado(buffer, ancho);
    esperarAtendiendo(retardo);
    if (artnetOcupado()) return;
    limpiarMatrizCompleta();
    esperarAtendiendo(retardo / 2);
  }
  if (!artnetOcupado()) {
    mostrarCentrado(buffer, ancho);
    esperarAtendiendo(800);
  }
  limpiarMatrizCompleta();
}

void efectoStrobo(const String &texto, int velocidad) {
  if (!textoEntra64(texto)) { mostrarRebote(texto, velocidad); return; }
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);

  for (int i = 0; i < 10 && !artnetOcupado(); i++) {
    mostrarCentrado(buffer, ancho);
    esperarAtendiendo(60);
    if (artnetOcupado()) return;
    limpiarMatrizCompleta();
    esperarAtendiendo(60);
  }
  if (!artnetOcupado()) {
    mostrarCentrado(buffer, ancho);
    esperarAtendiendo(600);
  }
  limpiarMatrizCompleta();
}

void efectoAscii(const String &texto, int velocidad) {
  if (!textoEntra64(texto)) { mostrarRebote(texto, velocidad); return; }
  const char *simbolos = "!@#$%&*01XZ#=+";
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);
  int retardo = constrain(200 - velocidad, 50, 200);

  for (int vuelta = 0; vuelta < 8 && !artnetOcupado(); vuelta++) {
    bool esFinal = (vuelta == 7);
    String ruidoso = texto;
    for (unsigned int i = 0; i < ruidoso.length(); i++) {
      if (texto[i] != ' ' && !esFinal && random(0, 3) != 0) {
        ruidoso[i] = simbolos[random(0, 14)];
      }
    }
    int a2 = renderizarTexto64(ruidoso, buffer);
    if (a2 <= ANCHO_TOTAL) mostrarCentrado(buffer, a2);
    esperarAtendiendo(retardo);
  }
  if (!artnetOcupado()) {
    mostrarCentrado(buffer, ancho);
    esperarAtendiendo(800);
  }
  limpiarMatrizCompleta();
}

void efectoScanHorizontal(const String &texto, int velocidad) {
  if (!textoEntra64(texto)) { mostrarRebote(texto, velocidad); return; }
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);
  int off = (ANCHO_TOTAL - ancho) / 2;
  int pasoMs = constrain(110 - velocidad, 10, 100);
  uint8_t frame[ANCHO_TOTAL];
  for (int c = 0; c < ANCHO_TOTAL; c++) frame[c] = 0;

  for (int i = 0; i < ancho && !artnetOcupado(); i++) {
    frame[off + i] = buffer[i];
    mostrarBuffer(frame);
    esperarAtendiendo(pasoMs);
  }
  if (!artnetOcupado()) esperarAtendiendo(900);
  limpiarMatrizCompleta();
}

void efectoWipe(const String &texto, int velocidad) {
  if (!textoEntra64(texto)) { mostrarRebote(texto, velocidad); return; }
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);
  int off = (ANCHO_TOTAL - ancho) / 2;
  int pasoMs = constrain(110 - velocidad, 10, 100);
  uint8_t frame[ANCHO_TOTAL];

  for (int n = 1; n <= ancho && !artnetOcupado(); n++) {
    for (int c = 0; c < ANCHO_TOTAL; c++) frame[c] = 0;
    for (int i = ancho - n; i < ancho; i++) frame[off + i] = buffer[i];
    mostrarBuffer(frame);
    esperarAtendiendo(pasoMs);
  }
  if (!artnetOcupado()) esperarAtendiendo(900);
  limpiarMatrizCompleta();
}

void efectoCrecer(const String &texto, bool haciaArriba, int velocidad) {
  if (!textoEntra64(texto)) { mostrarRebote(texto, velocidad); return; }
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);
  int off = (ANCHO_TOTAL - ancho) / 2;
  int retardo = constrain(300 - velocidad, 40, 300);
  uint8_t mascara = 0;

  for (int paso = 0; paso < 8; paso++) {
    // Usa la calibracion bitFila[] -> funciona en cualquier panel.
    mascara |= bitFila[haciaArriba ? (7 - paso) : paso];
    if (artnetOcupado()) return;

    uint8_t frame[ANCHO_TOTAL];
    for (int c = 0; c < ANCHO_TOTAL; c++) {
      bool activo = (c >= off && c < off + ancho);
      frame[c] = activo ? (buffer[c] & mascara) : 0;
    }
    mostrarBuffer(frame);
    esperarAtendiendo(retardo);
  }
  if (!artnetOcupado()) esperarAtendiendo(900);
  limpiarMatrizCompleta();
}

void efectoDissolve(const String &texto, int velocidad) {
  if (!textoEntra64(texto)) { mostrarRebote(texto, velocidad); return; }
  uint8_t buffer[ANCHO_TOTAL];
  int ancho = renderizarTexto64(texto, buffer);
  int off = (ANCHO_TOTAL - ancho) / 2;
  int retardo = constrain(300 - velocidad, 30, 300);

  uint8_t colPix[512], bitPix[512];
  int n = 0;
  for (int i = 0; i < ancho; i++) {
    for (int b = 0; b < 8; b++) {
      if ((buffer[i] & (1 << b)) && n < 512) {
        colPix[n] = off + i;
        bitPix[n] = b;
        n++;
      }
    }
  }
  for (int i = n - 1; i > 0; i--) {
    int j = random(0, i + 1);
    uint8_t tc = colPix[i]; colPix[i] = colPix[j]; colPix[j] = tc;
    uint8_t tb = bitPix[i]; bitPix[i] = bitPix[j]; bitPix[j] = tb;
  }

  uint8_t frame[ANCHO_TOTAL];
  for (int c = 0; c < ANCHO_TOTAL; c++) frame[c] = 0;
  int paso = n / 24; if (paso < 1) paso = 1;

  for (int idx = 0; idx < n && !artnetOcupado(); idx += paso) {
    int hasta = idx + paso; if (hasta > n) hasta = n;
    for (int k = idx; k < hasta; k++) frame[colPix[k]] |= (1 << bitPix[k]);
    mostrarBuffer(frame);
    esperarAtendiendo(retardo);
  }
  if (!artnetOcupado()) {
    mostrarCentrado(buffer, ancho);
    esperarAtendiendo(900);
  }
  limpiarMatrizCompleta();
}