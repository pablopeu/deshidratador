# Sketch Horno

Ver [README del proyecto](../README.md) para compilacion y uso Linux,
[reglas permanentes](../AGENTS.md) y [pruebas](../docs/PRUEBAS.md).
Referencia de compilación y almacenamiento en [documentación técnica](../docs/REFERENCIA_TECNICA.md).


Rama de desarrollo `feature/control-ssr`, versión 1.9.11: relé existente del
ventilador en GPIO 23, SSR de resistencia en GPIO 4. Cooldown ≤35 °C durante 30 s
o máximo 20 min. PI/PID y autotune local disponibles; sin calibración guardada usa histéresis.
Contrato, bancos NVS y límites en el [plan de implementación](../docs/PLAN_CONTROL_SSR.md). Validación en PC;
integración física pendiente.
