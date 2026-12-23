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
constexpr int FAN_RELAY = 23;  // El rele existente conserva su conexion.
constexpr int HEATER_SSR = 4;  // Mismo lateral: junto al GPIO 16, sin pin de strapping.

// Ajustar si un paso fisico del encoder produce varios cambios o gira al reves.
constexpr int ENC_STEPS = 4;
constexpr int ENC_SIGN = 1;

// Afecta solamente la telemetria periodica; nunca control, NVS, red ni protecciones.
constexpr bool SERIAL_VERBOSE = true;

// Direccion I2C del LCD (alternativa frecuente: 0x3F).
constexpr uint8_t LCD_ADDR = 0x27;

// Verificar polaridad del driver sin conectar la carga de 220 V.
constexpr bool FAN_ACTIVE_LOW = false;
constexpr bool HEATER_ACTIVE_LOW = false;

// Limites de valores editables desde LCD y Telegram; temperatura en grados C, tiempo en horas.
constexpr int MIN_TEMP = 20;
constexpr int MAX_TEMP = 80;
constexpr int MIN_HOURS = 1;
constexpr int MAX_HOURS = 99;

// Histeresis simetrica; HIGH_LIMIT es un corte independiente del setpoint.
constexpr float HYST = 2.0f;
constexpr float HIGH_LIMIT = 85.0f;

// Tiempos de control en milisegundos. SAVE_MS fija el intervalo de checkpoint NVS.
constexpr uint32_t MIN_OFF_MS = 10000;
constexpr uint32_t SAVE_MS = 30000;
constexpr uint32_t SSR_WINDOW_MS = 2000;
constexpr uint32_t TUNE_MAX_MS = 45 * 60000;
constexpr uint32_t TUNE_LEG_MS = 15 * 60000;
constexpr uint32_t TUNE_RESPONSE_MS = 3 * 60000;
// Valores iniciales para simulacion; validar termicamente al integrar el horno.
constexpr float COOLDOWN_TEMP = 35.0f;
constexpr uint32_t COOLDOWN_STABLE_MS = 30000;
constexpr uint32_t COOLDOWN_MAX_MS = 20 * 60000;
// Margen de 50 ms sobre los 750 ms de conversion a 12 bits.
constexpr uint32_t SENSOR_CONVERSION_MS = 800;
constexpr uint32_t SENSOR_PERIOD_MS = 1000;
constexpr uint32_t SENSOR_TIMEOUT_MS = 3000;
// Recuperacion confirmada para retomar automaticamente o por orden explicita.
constexpr unsigned SENSOR_RECOVERY_READINGS = 3;
constexpr uint32_t SENSOR_RECOVERY_MS = 2000;
constexpr uint32_t SENSOR_AUTO_WINDOW_MS = 5000;
constexpr uint32_t SENSOR_LAST_GOOD_MS = 5000;

// Reintento explicito de STA si la reconexion automatica no recupera una IP.
constexpr uint32_t WIFI_RETRY_MS = 30000;

// Tiempo maximo del portal WiFi y de una edicion LCD sin confirmar.
constexpr uint32_t PORTAL_MS = 300000;

constexpr uint32_t EDIT_TIMEOUT_MS = 30000;
constexpr uint32_t MENU_TIMEOUT_MS = 5000;
constexpr uint32_t CONTROL_MENU_TIMEOUT_MS = 15000;
constexpr uint32_t PROGRAM_MENU_TIMEOUT_MS = 20000;
// Vista de lectura durante ciclo activo, sin actividad local del encoder.
constexpr uint32_t READING_VIEW_MS = 30000;

// El RTC y TLS usan UTC; la interfaz muestra hora local de Buenos Aires (UTC-3).
constexpr int32_t LOCAL_UTC_OFFSET_SECONDS = -3 * 3600;

// ArduinoOTA: nombre de red, clave y puerto. No exponer el puerto a Internet.
constexpr char OTA_HOSTNAME[] = "horno-esp32";
constexpr uint16_t OTA_PORT = 3232;

// Valores de fabrica, usados cuando no existe un registro NVS.
constexpr uint32_t DEFAULT_TEMP = 60;
constexpr uint32_t DEFAULT_HOURS = 8;
}  // namespace cfg
