# Sketch Horno

El firmware 2.0.11 usa el relé del ventilador en GPIO 23 y el SSR de la
resistencia en GPIO 4. El enfriamiento termina a 35 °C o menos durante
30 segundos continuos, o tras un máximo de 20 minutos. La histéresis se usa
hasta confirmar una calibración para PI o PID.

- [Guía de uso](../README.md)
- [Compilación, pinout y almacenamiento](../docs/REFERENCIA_TECNICA.md)
- [Carga OTA desde Debian](../docs/RUNBOOK_OTA_DEBIAN.md)
- [Contrato de PI/PID y autotune](../docs/PLAN_CONTROL_SSR.md)
- [Resultados de pruebas](../docs/PRUEBAS.md)
