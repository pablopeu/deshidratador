#pragma once
#include <stdint.h>  // C/C++ standard library (no Arduino library to install)

namespace cfg
{

// GPIO del lado derecho (antena arriba, USB abajo) del NodeMCU WROOM-32.
// SDA/SCL compartidos por LCD y RTC; ambos alimentados a 3,3 V.
// Se evitan pines de strapping, UART0 y memoria flash.
constexpr int SDA_PIN = 21;
constexpr int SCL_PIN = 22;
constexpr int ENC_A = 19;
constexpr int ENC_B = 18;
constexpr int ENC_SW = 17;
constexpr int ONE_WIRE = 16;
constexpr int RELAY = 23;

// Ajustar si un paso fisico del encoder produce varios cambios o gira al reves.
constexpr int ENC_STEPS = 4;
constexpr int ENC_SIGN = 1;

// Diagnostico de banco: mantener la carga desconectada.
// DEBUG_RELAY_ENABLE permite probar el rele real con el controlador normal.
// NO conectar resistencia ni ventilador de 220 V en este modo de banco.
// Ambos modos guardan y recuperan ciclos. Registros separados para no
// reanudar una prueba de banco al pasar a produccion.
constexpr bool DEBUG_BENCH = true;
constexpr bool DEBUG_RELAY_ENABLE = true;
constexpr bool HEAT_ENABLED = !DEBUG_BENCH || DEBUG_RELAY_ENABLE;
constexpr bool DEBUG_NETWORK = true;  // false para repetir sin WiFi/Telegram/OTA

// Direccion I2C del LCD (alternativa frecuente: 0x3F).
constexpr uint8_t LCD_ADDR = 0x27;

// Verificar polaridad del driver sin conectar la carga de 220 V.
constexpr bool RELAY_ACTIVE_LOW = false;  // verify with load disconnected before connecting mains

// Limites de valores editables desde LCD y Telegram; temperatura en grados C, tiempo en horas.
constexpr int PROD_MIN_TEMP = 40;
constexpr int DEBUG_MIN_TEMP = 20;
constexpr int MIN_TEMP = DEBUG_BENCH ? DEBUG_MIN_TEMP : PROD_MIN_TEMP;
constexpr int MAX_TEMP = 80;
constexpr int MIN_HOURS = 1;
constexpr int MAX_HOURS = 99;

// Histeresis simetrica; HIGH_LIMIT es un corte independiente del setpoint.
constexpr float HYST = 2.0f;
constexpr float HIGH_LIMIT = 85.0f;

// Tiempos de control en milisegundos. SAVE_MS fija el intervalo de checkpoint NVS.
constexpr uint32_t MIN_OFF_MS = 10000;
constexpr uint32_t SAVE_MS = 30000;
// Margen de 50 ms sobre los 750 ms de conversion a 12 bits.
constexpr uint32_t SENSOR_CONVERSION_MS = 800;
constexpr uint32_t SENSOR_PERIOD_MS = 1000;
constexpr uint32_t SENSOR_TIMEOUT_MS = 3000;

// Reintento explicito de STA si la reconexion automatica no recupera una IP.
constexpr uint32_t WIFI_RETRY_MS = 30000;

// Tiempo maximo del portal WiFi y de una edicion LCD sin confirmar.
constexpr uint32_t PORTAL_MS = 300000;

// Clave fija del AP local de configuracion (uso personal).
// No es la clave de la red WiFi domestica. WPA2 requiere al menos 8 caracteres.
constexpr uint32_t EDIT_TIMEOUT_MS = 30000;

// ArduinoOTA: nombre de red, clave y puerto. No exponer el puerto a Internet.
constexpr char OTA_HOSTNAME[] = "horno-esp32";
constexpr uint16_t OTA_PORT = 3232;

// Valores de fabrica, usados cuando no existe un registro NVS.
constexpr uint32_t DEFAULT_TEMP = 60;
constexpr uint32_t DEFAULT_HOURS = 8;
}  // namespace cfg

#include "Secrets.h"
