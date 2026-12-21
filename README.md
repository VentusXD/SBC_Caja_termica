# Sistema de Control Térmico Autónomo (Caja Térmica)

**Sistemas Basados en Computador (SBC) · Grado en Ingeniería de Computadores**  
ETSI Sistemas Informáticos · Universidad Politécnica de Madrid

---

## 1. Grupo: `SBC26M12`
- **Espacio de trabajo:** https://github.com/VentusXD/SBC_Caja_termica.git

| Miembro | Nombre y apellidos |
| :---: | :--- |
| 1 | `JIANG CHEN, YIJUN` |
| 2 | `LU, WENKAI` |
| 3 | `SANZ NIETO, SERGIO` |
| 4 | `YIN, JUNJIE` |

---

## 2. Objetivo del proyecto
Desarrollar un sistema para controlar la temperatura de una caja mediante una célula Peltier bidireccional (calentamiento y enfriamiento). El dispositivo permite el ajuste y bloqueo de las consignas tanto de forma local (mediante botones físicos y pantalla TFT) como remota a través de ThingsBoard, incorporando conectividad Wi-Fi mediante una placa pasarela dedicada (`ESP32-S3`) y gestión del ventilador auxiliar (mediante relé de 12 V) y bomba de agua.

---


## 3. Prototipo final
<<<<<<< HEAD

<img width="678" height="382" alt="image" src="https://github.com/user-attachments/assets/cec368c6-7bf5-4692-8b23-ef10585baec4" />
<img width="315" height="432" alt="image" src="https://github.com/user-attachments/assets/268ad525-7b67-4d1f-b15b-671791cc588b" />
=======
<img width="317" height="427" alt="image" src="https://github.com/user-attachments/assets/ce1a2317-999c-4de1-8094-2ad2a55ae9be" />
<img width="671" height="373" alt="image" src="https://github.com/user-attachments/assets/9b5877e3-11c0-430b-a641-fa4cbf646b7b" />
>>>>>>> f74b7cb209cd81eeef495876e886d37413200842


## 4. Lista de componentes

| Componente / modelo | Fabricante | Ref. fabricante | Cantidad | Función | Proveedor |
| :--- | :--- | :--- | :---: | :--- | :--- |
| ESP32-WROOM-32 | Espressif / Seeit | ESP32-DEV-30P | 1 | Controlador principal, sensores, control PI, LCD y botones | Inventario SBC |
<<<<<<< HEAD
| ESP32-S3 | Espressif | — | 1 | Pasarela (Gateway) Wi-Fi y comunicación MQTT con ThingsBoard | Comprado |
=======
| ESP32-S3 | Espressif | — | 1 | Pasarela (Gateway) Wi-Fi y comunicación MQTT con ThingsBoard | Inventario SBC |
>>>>>>> f74b7cb209cd81eeef495876e886d37413200842
| Pmod HYGRO (HDC1080) | Digilent | 410-347 | 1 | Sensor de temperatura y humedad ambiente (I²C) | Inventario SBC |
| Sonda sumergible DS18B20 | Maxim / Analog | DS18B20 | 1 | Sensor de temperatura del líquido/tanque (1-Wire) | Inventario SBC |
| Driver Puente H BTS7960 (43 A) | Infineon / Genérico | BTS7960B | 1 | Etapa de potencia bidireccional PWM para Peltier | Inventario SBC |
| Conjunto Célula Peltier TEC1-12708 | Adafruit | 1335 | 1 | Actuador termoeléctrico (calor / frío) | Electrónica Embajadores |
| Relé 12 V | Genérico | — | 1 | Conmutación del ventilador auxiliar desde `GPIO33` | Inventario SBC |
<<<<<<< HEAD
| Pantalla TFT LCD 240×240 (ST7789) | Digilent | GMT130-V1.0 | 1 | Interfaz visual local de estado y consigna (SPI) | Comprado |
| Botones (Pmod BTN) | Digilent | — | 1 | Selección de temperatura (`UP`, `DOWN`, `SET`, `RESET`) | Inventario SBC |
| Fuente de alimentación (3,3 V / 5 V / 12 V) | Genérico | — | 1 | Alimentación de etapa de potencia (12 V para Peltier/BTS7960/ventilador) y salida directa de 3,3 V para bomba de agua | Inventario SBC |
| Protoboard 830 puntos | RS PRO | — | 1 | Montaje e interconexión del prototipo | Comprado |
=======
| Pantalla TFT LCD 240×240 (ST7789) | Digilent | GMT130-V1.0 | 1 | Interfaz visual local de estado y consigna (SPI) | Inventario SBC |
| Botones (Pmod BTN) | Digilent | — | 1 | Selección de temperatura (`UP`, `DOWN`, `SET`, `RESET`) | Inventario SBC |
| Fuente de alimentación (3,3 V / 5 V / 12 V) | Genérico | — | 1 | Alimentación de etapa de potencia (12 V para Peltier/BTS7960/ventilador) y salida directa de 3,3 V para bomba de agua | Inventario SBC |
| Protoboard 830 puntos | RS PRO | — | 1 | Montaje e interconexión del prototipo | Inventario SBC |
>>>>>>> f74b7cb209cd81eeef495876e886d37413200842

---

## 5. Arquitectura del sistema 

### 5.1. Diagrama de definición de bloques (BDD)

<img width="1628" height="387" alt="image" src="https://github.com/user-attachments/assets/d6fed726-8ac9-44bd-a854-2228e6c1b089" />

El sistema **Caja Térmica** se divide en **dos placas** interconectadas mediante un enlace serie UART (compartiendo masa común `GND`):
1. **Nodo controlador (`Caja_Termica` – ESP32-WROOM-32):** Gestiona los dos sensores térmicos (`Pmod HYGRO / HDC1080` por I²C y `DS18B20` por 1-Wire), la etapa de actuación formada por el puente H `BTS7960`, la célula `Peltier TEC1-12708`, el ventilador auxiliar (mediante relé de 12 V) y la interfaz local (`Pantalla LCD` por SPI y `Botonera` de 4 pulsadores). La bomba de agua se alimenta directamente a **3,3 V** desde la fuente.
2. **Nodo pasarela (`Caja_Gateway_ESP32S3` – ESP32-S3):** Se encarga de la conectividad Wi-Fi (aprovisionamiento SoftAP y modo bajo consumo) y de la comunicación MQTT con **ThingsBoard Cloud**.

Ambos firmwares están desarrollados sobre **ESP-IDF 5.5**.

### 5.2. Diagrama de bloques internos (IBD)

<img width="1415" height="502" alt="image" src="https://github.com/user-attachments/assets/6cc5e5a4-4ce3-49fc-8d6f-158b2a057690" />

El nodo controlador lee las temperaturas cada segundo, ejecuta el lazo de control PI y envía tramas JSON de telemetría por **UART** (`UART_NUM_2`, `115200` baudios) hacia el nodo pasarela **ESP32-S3** (`GPIO18` RX). El ESP32-S3 parsea las tramas JSON, se conecta a la red local tras el aprovisionamiento mediante SoftAP, publica las lecturas hacia **ThingsBoard Cloud** mediante MQTT (`v1/devices/me/telemetry`) y recibe comandos remotos RPC (`setValor`).

### 5.3. Arquitectura lógica del firmware
<img width="1057" height="578" alt="image" src="https://github.com/user-attachments/assets/95299ab5-c22a-42cc-abea-51f3bc2688c9" />

El firmware se estructura sobre **FreeRTOS** en tareas concurrentes:

**En el nodo controlador (`Caja_Termica`):**
- **Adquisición (`read_ds18b20` y `read_hdc1080`):** Muestreo periódico cada **1000 ms** de la temperatura del líquido y las condiciones ambientales.
- **Interfaz y control de estados (`button` + `temp_button`):** Captura pulsaciones mediante interrupciones GPIO con antirrebote por software de **20 ms**, enviando eventos a una cola FreeRTOS (`q`) que conmuta entre los modos `SELECCION` y `BLOQUEADO`.
- **Lazo de control PI (`peltier_task` + `bts7960`):** Ejecuta cada **1 s** el cálculo proporcional-integral con *anti-windup*, protecciones de retardo en arranque (`3 s`), post-enfriamiento (`30 s`) e inversión de polaridad (`30 s`).
- **Visualización (`lcd_task`):** Refresca la pantalla TFT cada **200 ms** protegida por un mutex recursivo.
- **Enlace UART:** Envía periódicamente las lecturas en formato JSON al ESP32-S3.

**En el nodo pasarela (`Caja_Gateway_ESP32S3`):**
- **Aprovisionamiento y red (`wifi_provisioning`):** Gestiona el portal cautivo inicial (`AP+STA`) y el paso a modo bajo consumo (`WIFI_PS_MIN_MODEM`) una vez obtenida la IP.
- **Telemetría y RPC (`mqtt_tb`):** Recibe las tramas JSON desde el controlador por UART, las publica en ThingsBoard Cloud y atiende comandos RPC.

### 5.4. Diagrama de máquina de estados

<img width="1520" height="398" alt="image" src="https://github.com/user-attachments/assets/bb491750-0a25-485d-abe9-83fe80f14466" />

Para coordinar los botones con el encendido seguro de la célula Peltier y el ventilador auxiliar, el firmware sigue una máquina de estados con cinco fases (mientras que la bomba de agua permanece alimentada de forma directa a **3,3 V** desde la fuente):

- **Selección (`ESTADO_SELECCION`):** Es el estado de partida al encender el sistema. Tanto la Peltier como el relé de 12 V (ventilador) están apagados y el usuario puede subir o bajar la temperatura deseada (la interfaz permite recorrer de **0 °C a 100 °C**, partiendo de **20 °C**, y el lazo PI acepta consignas válidas entre **5 °C y 55 °C**) usando `BTN_UP` y `BTN_DOWN`.
- **Arranque auxiliar (`ARRANQUE_AUX`):** Al confirmar con `BTN_SET` una consigna válida (`5–55 °C`), primero se activa el **Relé 12 V** para encender el ventilador y se esperan **3 segundos** antes de darle potencia a la Peltier, asegurando el flujo de refrigeración.
- **Regulación activa (`ESTADO_BLOQUEADO`):** Se habilita el driver `BTS7960` y entra en marcha el lazo de control PI para calentar (`RPWM`) o enfriar (`LPWM`) hasta alcanzar la consigna. Si hace falta cambiar de modo calor a frío (o viceversa), el sistema aplica una pausa de **30 segundos** para proteger la célula frente a cambios bruscos de polaridad.
- **Fallo de sensor (`FALLO_SENSOR`):** Si se producen **3 lecturas inválidas seguidas** (`NaN` o fuera de `0–55 °C`), la potencia de la Peltier se corta (`PWM = 0`) manteniendo el ventilador (relé de 12 V) encendido hasta recibir una lectura válida, momento en el que se reanuda el control.
- **Post-enfriamiento (`POST_ENFRIAMIENTO`):** Si en cualquier momento se pulsa `BTN_RESET`, se corta la alimentación de la Peltier al instante y la consigna vuelve a **20 °C**. Sin embargo, el ventilador (relé de 12 V) sigue funcionando **30 segundos** más para evacuar el calor acumulado antes de volver al estado inicial.

### 5.5. Parámetros técnicos del firmware

| Parámetro | Valor configurado | Referencia |
| :--- | :--- | :--- |
| ESP-IDF | `5.5` (compatible `>= 4.1.0`) | [idf_component.yml](Caja_Termica/main/idf_component.yml) |
| Componentes externos | `grstat/hdc1080 (^1.0.2)`, `espressif/ds18b20 (^0.4.0)`, `espressif/onewire_bus (*)` | [idf_component.yml](Caja_Termica/main/idf_component.yml) |
| Frecuencia PWM Peltier (MCPWM) | `20 000 Hz` (resolución timer `10 MHz`) | [bts7960.h](Caja_Termica/components/bts7960/include/bts7960.h) |
| Ganancias Control PI | `Kp = 10.0 %/°C`, `Ki = 0.02 %/(°C·s)` | [bts7960.h](Caja_Termica/components/bts7960/include/bts7960.h) |
| Límites de potencia salida | Mínima `8 %` · Máxima `90 %` | [bts7960.h](Caja_Termica/components/bts7960/include/bts7960.h) |
| Rango temperatura consigna | `5.0 °C` a `55.0 °C` (UI `0–100 °C`, paso `1 °C`) | [bts7960.h](Caja_Termica/components/bts7960/include/bts7960.h) / [temp_button.c](Caja_Termica/components/temp_button/temp_button.c) |
| Rango lectura válida sensor | `0.0 °C` a `55.0 °C` (máx. `3` lecturas inválidas seguidas) | [bts7960.h](Caja_Termica/components/bts7960/include/bts7960.h) |
| Tiempos de seguridad | Arranque auxiliar `3 s` · Inversión `30 s` · Post-apagado `30 s` | [bts7960.h](Caja_Termica/components/bts7960/include/bts7960.h) |
| Periodo muestreo y control | `1000 ms` (sensores y PI) · `200 ms` (refresco LCD) | [main.c](Caja_Termica/main/main.c) |
| Antirrebote botonera | `20 ms` por máquina de estados + ISR `ANYEDGE` | [button.c](Caja_Termica/components/button/button.c) |
| Dirección I²C Pmod HYGRO | `0x40` (`400 kHz`, resolución 14 bits) | [main.c](Caja_Termica/main/main.c) |
| Enlace UART entre placas | Tramas JSON (`UART_NUM_2` en ESP32 → `GPIO18` RX en ESP32-S3) | [main.c](Caja_Termica/main/main.c) / [main.c](Caja_Gateway_ESP32S3/main/main.c) |
| Broker MQTT ThingsBoard | `mqtt://mqtt.eu.thingsboard.cloud:1883` | [mqtt_tb.c](Caja_Gateway_ESP32S3/components/mqtt_tb/mqtt_tb.c) |

---

## 6. Diseño electrónico y conexiones

### 6.1. Circuito esquemático

<<<<<<< HEAD
<img width="8980" height="6435" alt="esp32proyecto2 (1)" src="https://github.com/user-attachments/assets/6733b8ea-4b4c-440e-8cf7-dde4307d8789" />
=======
<img width="8980" height="6435" alt="esp32proyecto2" src="https://github.com/user-attachments/assets/fadb7953-d633-4d79-b31a-43564e59f5c3" />
>>>>>>> f74b7cb209cd81eeef495876e886d37413200842

El circuito alimenta los sensores y la lógica de control a **3,3 V** desde el ESP32, la **bomba de agua** directamente desde la salida de **3,3 V** de la fuente de alimentación, y la etapa de potencia (puente H **BTS7960**, célula **Peltier** y **ventilador** vía relé de 12 V) desde la línea de **12 V**, compartiendo masa común (`GND`). La placa pasarela **ESP32-S3** comparte igualmente la referencia de masa (`GND`) con el nodo controlador para la comunicación serie UART.

### 6.2. Pinout de conexiones

| Placa / Pin | Componente(s) | Pin periférico | Señal / función |
| :--- | :--- | :--- | :--- |
| ESP32 – `GPIO21` | Pmod HYGRO (HDC1080) | `SDA` | I²C: línea de datos (pull-up interno) |
| ESP32 – `GPIO22` | Pmod HYGRO (HDC1080) | `SCL` | I²C: reloj (`400 kHz`) |
| ESP32 – `GPIO4` | Sonda DS18B20 | `DQ` | Bus 1-Wire (periférico RMT) |
| ESP32 – `GPIO25` | Driver BTS7960 | `RPWM` | PWM calentamiento (`20 kHz`) |
| ESP32 – `GPIO26` | Driver BTS7960 | `LPWM` | PWM enfriamiento (`20 kHz`) |
| ESP32 – `GPIO27` | Driver BTS7960 | `R_EN` + `L_EN` | Habilitación del puente H |
| ESP32 – `GPIO33` | Ventilador (vía Relé 12 V) | Control | Activación del ventilador auxiliar |
| Fuente – `3,3 V` | Bomba de agua | `VCC` | Alimentación directa desde la fuente (`3,3 V / 5 V / 12 V`) |
| ESP32 – `GPIO17` | Pantalla TFT LCD | `SCL` | SPI2: reloj (`20 MHz`) |
| ESP32 – `GPIO16` | Pantalla TFT LCD | `SDA` | SPI2: MOSI (datos hacia pantalla) |
| ESP32 – `GPIO15` | Pantalla TFT LCD | `CS` | SPI2: selección de chip |
| ESP32 – `GPIO2` | Pantalla TFT LCD | `DC` | Selección Dato / Comando |
| ESP32 – `GPIO5` | Botonera local | `BTN_UP` | Incrementar temperatura objetivo |
| ESP32 – `GPIO18` | Botonera local | `BTN_DOWN` | Decrementar temperatura objetivo |
| ESP32 – `GPIO19` | Botonera local | `BTN_RESET` | Parada y desbloqueo (`20 °C`) |
| ESP32 – `GPIO23` | Botonera local | `BTN_SET` | Confirmar y bloquear consigna |
| ESP32 – `GPIO32` (TX) | ESP32-S3 (Gateway) | `GPIO18` (RX) | UART2: envío de telemetría JSON (`115200 bps`) |
| ESP32-S3 – `GPIO17` (TX) | ESP32 (Controlador) | RX libre | UART: canal reservado para comandos |
| ESP32 – `3V3` | Sensores, LCD, Botones, BTS7960 | `VCC` | Alimentación lógica 3,3 V |
| Ambas placas – `GND` | Todos los módulos | `GND` | Masa común del sistema |

---


<<<<<<< HEAD
## 7. Casos de uso y vídeos demostrativos
**Vídeo general del proyecto:**

https://upm365.sharepoint.com/:f:/s/SBC26M12-Documentos/IgDRHXYKqj2pRqKT7YPcIUtTARP7K23mhLYmt98b4xiziiA?e=BRg6Sn

=======
## 7.Vídeo demostrativo
**Vídeo general del proyecto:**

https://upm365.sharepoint.com/:f:/s/SBC26M12-Documentos/IgDRHXYKqj2pRqKT7YPcIUtTARP7K23mhLYmt98b4xiziiA?e=JSPOCN
>>>>>>> f74b7cb209cd81eeef495876e886d37413200842

---


## 8. Evidencias sobre implementación de los retos de la asignatura
**Sí** significa que la funcionalidad se encuentra implementada en el código fuente; **No\*** indica que no consta su implementación en la versión final.

| Funcionalidad | ¿Implementado? | Descripción / evidencia |
| :--- | :---: | :--- |
| **Sensores** | **Sí** | Dos sensores térmicos: `HDC1080` (I²C, temperatura y humedad ambiente) y `DS18B20` (1-Wire RMT, temperatura del líquido) |
| **Actuadores** | **Sí** | Célula Peltier `TEC1-12708` gobernada por puente H `BTS7960` (MCPWM bidireccional), ventilador auxiliar vía relé de 12 V en `GPIO33` y bomba de agua a 3,3 V |
| **Plataforma IoT** | **Sí** | Integración con **ThingsBoard Cloud** mediante cliente MQTT ejecutado en la placa pasarela `ESP32-S3` |
| ↳ Paneles de monitorización de datos | **Sí** | Publicación JSON de variables en el topic `v1/devices/me/telemetry` |
| ↳ Alarmas y reglas / RPC | **Sí** | Suscripción a peticiones RPC (`v1/devices/me/rpc/request/+`) y procesado JSON con `cJSON` (`setValor`) |
| **Punto de acceso para configurar Wi-Fi y/u otros parámetros** | **Sí** | Modo `AP+STA` (`esp_tutorial`), servidor HTTP embebido (`/`, `/scan`, `/connect`, `/status`) y almacenamiento en Flash/NVS en el `ESP32-S3` |
| **Telegram unidireccional** | **No\*** | No implementado directamente en el firmware (delegable en reglas externas de ThingsBoard) |
| **Telegram bidireccional** | **No\*** | No implementado; el control remoto bidireccional se realiza mediante MQTT RPC en ThingsBoard |
| **Bluetooth** | **No\*** | No utilizado; la conectividad inalámbrica emplea Wi-Fi IEEE 802.11 |
| **Actualización remota de firmware (OTA)** | **No\*** | Descartado de la versión final del prototipo |
| **Estrategias de ahorro de consumo** | **Sí** | Conmutación automática de `WIFI_MODE_APSTA` a `WIFI_MODE_STA` y activación de `WIFI_PS_MIN_MODEM` tras obtener IP en el `ESP32-S3` |

### 8.0. Trazabilidad de los retos en el código fuente

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| **Sensores** | [Inicialización](Caja_Termica/main/main.c), [1-Wire RMT](Caja_Termica/components/ds18b20_sub/ds18b20_sub.c) | Bus I²C (`0x40`) y `GPIO4`, tareas FreeRTOS a 1 Hz (`Caja_Termica`) |
| **Actuadores y Control PI** | [BTS7960](Caja_Termica/components/bts7960/bts7960.c), [cabecera PI](Caja_Termica/components/bts7960/include/bts7960.h), [control_temp](Caja_Termica/components/control_temp) | MCPWM 20 kHz, algoritmo PI con *anti-windup* y ventilador (relé 12 V) en `GPIO33` |
| **Interfaz Local (HMI)** | [LCD](Caja_Termica/components/LCD), [SPI](Caja_Termica/components/SPI), [botonera](Caja_Termica/components/button/button.c), [lógica](Caja_Termica/components/temp_button/temp_button.c) | TFT 240×240 con mutex recursivo; antirrebote 20 ms y máquina de estados |
| **Comunicación entre placas** | [main.c controlador](Caja_Termica/main/main.c), [main.c gateway](Caja_Gateway_ESP32S3/main/main.c) | Enlace serie UART a `115200 bps` con tramas JSON entre ESP32 y ESP32-S3 |
| **IoT** | [Cliente MQTT](Caja_Gateway_ESP32S3/components/mqtt_tb/mqtt_tb.c), [cabecera](Caja_Gateway_ESP32S3/components/mqtt_tb/include/mqtt_tb.h) | Telemetría JSON y *handler* RPC (`Caja_Gateway_ESP32S3`) |
| **Paneles y reglas** | Configuración externa en ThingsBoard | Sin exportación JSON aportada en el repositorio |
| **Access Point** | [Provisioning](Caja_Gateway_ESP32S3/components/wifi_provisioning/src/wifi_provisioning.c), [formulario web](Caja_Gateway_ESP32S3/components/wifi_provisioning/webpage/index.html) | SoftAP `esp_tutorial`, servidor HTTP y persistencia Flash (`Caja_Gateway_ESP32S3`) |
| **Telegram uni/bidireccional** | No implementado en el firmware | Delegable en *Rule Chains* externas de ThingsBoard |
| **OTA** | No implementado | Eliminado de la versión final |
| **Bajo consumo** | [wifi_low_power_mode](Caja_Gateway_ESP32S3/components/wifi_provisioning/src/wifi_provisioning.c) | Paso de `WIFI_MODE_APSTA` a `WIFI_MODE_STA` y `WIFI_PS_MIN_MODEM` |

### 8.1. Punto de acceso y configuración
Al arrancar la placa pasarela (`Caja_Gateway_ESP32S3`), `wifi_provisioning_init()` configura el **ESP32-S3** en modo **`WIFI_MODE_APSTA`**, levantando el punto de acceso **`esp_tutorial`** (contraseña `test_esp`, canal 1, máximo 4 conexiones) y comprobando si existen credenciales previas guardadas en memoria Flash (`WIFI_STORAGE_FLASH`) para reconectar automáticamente. El servidor HTTP embebido sirve la página `index.html` con escaneo de redes (`/scan`), envío de credenciales (`/connect`) y consulta asíncrona de estado (`/status`).

### 8.2. Plataforma IoT: paneles y reglas
El módulo [`mqtt_tb.c`](Caja_Gateway_ESP32S3/components/mqtt_tb/mqtt_tb.c) del ESP32-S3 establece conexión con el bróker `mqtt://mqtt.eu.thingsboard.cloud:1883` autenticándose mediante *Access Token*. Publica las magnitudes recibidas del controlador por UART con QoS 1 en `v1/devices/me/telemetry` y permanece suscrito a `v1/devices/me/rpc/request/+` para recibir comandos de ajuste remoto (`setValor`) desde el panel de ThingsBoard.

<<<<<<< HEAD
<img width="1322" height="480" alt="image" src="https://github.com/user-attachments/assets/8442f537-f69f-4844-aecb-0140a89c51e1" />


=======
>>>>>>> f74b7cb209cd81eeef495876e886d37413200842
### 8.3. Telegram
No implementado directamente en el firmware. El control remoto bidireccional se realiza mediante peticiones **MQTT RPC** en ThingsBoard (`setValor`), mientras que las notificaciones automáticas por Telegram quedan planteadas como mejora futura mediante *Rule Chains* externas en la plataforma.

### 8.4. Política de ahorro energético
Dado que el sistema alimenta una célula Peltier y el ventilador desde la línea de 12 V (y la bomba desde 3,3 V), el ahorro energético se centra en **reducir el consumo y la interferencia radioeléctrica de la interfaz Wi-Fi** en el **ESP32-S3** una vez completada la configuración inicial. Cuando el evento `IP_EVENT_STA_GOT_IP` confirma la conexión exitosa al router externo, la función `wifi_low_power_mode()` en [`wifi_provisioning.c`](Caja_Gateway_ESP32S3/components/wifi_provisioning/src/wifi_provisioning.c) apaga el punto de acceso cambiando el modo de `WIFI_MODE_APSTA` a `WIFI_MODE_STA` y habilita el modo de ahorro de energía del módem (`WIFI_PS_MIN_MODEM`).

## 9. Limitaciones y aspectos de mejora

| Limitación / mejora | Impacto | Mejora propuesta |
| :--- | :--- | :--- |
| **Alimentación limitada (12 V / 5 A frente a 15 V / 8 A)** | La etapa de potencia requiere mayor corriente en pico, pero la alimentación disponible es de 12 V y 5 A. Se queda corta al activar la Peltier junto con el ventilador, pudiendo provocar caídas de tensión (*brownouts*) | Sustituir la fuente de 12 V por una alimentación capaz de entregar hasta 12–15 V y ≥ 8 A |
| **Sintonización fija del controlador PI** | Las constantes `Kp = 10.0` y `Ki = 0.02` pueden presentar sobreoscilación según el volumen de agua | Realizar ensayos de respuesta al escalón para ajustar parámetros PID o permitir ajustarlos vía RPC |
| **Montaje en protoboard** | Las corrientes elevadas de la célula Peltier no deben circular por protoboard por riesgo de sobrecalentamiento y caídas de tensión | Migrar las líneas de potencia a regletas de bornes o PCB dedicada con disipación térmica adecuada |
| **Ausencia de alertas push en móvil** | Actualmente la supervisión remota requiere abrir el panel web de ThingsBoard | Configurar una *Rule Chain* en ThingsBoard conectada a un bot de Telegram para alertas de temperatura |

---

## 10. Coste y dedicación reales

### 10.1. Coste en materiales

| Componente | Cantidad | Origen | Coste unitario real (€) | Importe pagado (€) | Reposición estimada (€) |
| :--- | :---: | :--- | :---: | :---: | :---: |
| ESP32-WROOM-32 | 1 | Inventario SBC | 7,87 € | 0,00 € | 7,87 € |
| Pmod HYGRO (HDC1080) | 1 | Inventario SBC | 15,62 € | 0,00 € | 15,62 € |
| Sonda DS18B20 | 1 | Inventario SBC | 7,90 € | 0,00 € | 7,90 € |
| Driver BTS7960 | 1 | Inventario SBC | 7,20 € | 0,00 € | 7,20 € |
| Conjunto Célula Peltier 75 W con Ventilador y Radiador (Adafruit) | 1 | Compra propia | 46,77 € | 46,77 € | 46,77 € |
| Bloque de refrigeración de agua | 1 | Compra propia | 5,00 € | 5,00 € | 5,00 € |
| Bomba | 1 | Compra propia | 3,00 € | 3,00 € | 3,00 € |
| Nevera de poliespán | 1 | Compra propia | 6,75 € | 6,75 € | 6,75 € |
| Tablas de corcho | 1 | Compra propia | 1,95 € | 1,95 € | 1,95 € |
| Bridas | 1 | Compra propia | 0,75 € | 0,75 € | 0,75 € |
| Tubo | 1 | Compra propia | 1,95 € | 1,95 € | 1,95 € |
| Malla | 1 | Compra propia | 1,50 € | 1,50 € | 1,50 € |
| Recipiente agua | 1 | Compra propia | 2,00 € | 2,00 € | 2,00 € |
| Pantalla TFT LCD 240×240 | 1 | Inventario SBC | 6,00 € | 0,00 € | 6,00 € |
| Botonera / Protoboard / Cables | 1 | Inventario SBC | 6,00 € | 0,00 € | 6,00 € |
| **Total** | — | — | **120,26 €** | **69,67 €** | **120,26 €** |

*Los componentes marcados como Inventario SBC proceden del laboratorio (no se incluye coste de la placa ESP32-S3 ni del relé de 12 V al ser material de inventario sin precio unitario especificado).*

### 10.2. Horas de trabajo reales (horas-persona)

| Actividad | YIJUN | WENKAI | SERGIO | JUNJIE | Total (h) |
| :--- | :---: | :---: | :---: | :---: | :---: |
| Selección de hardware y etapa de potencia | 2 | 2 | 2 | 2 | 8 |
| Código de sensores (`DS18B20`, `HDC1080`) | 11 | 9 | 4 | 9 | 33 |
| Control PI (`BTS7960`) e interfaz (`LCD` + botones) | 10 | 9 | 5 | 8 | 32 |
| Conectividad Wi-Fi y MQTT ThingsBoard | 2 | 2 | 1 | 2 | 7 |
| Pruebas, montaje y documentación | 10 | 10 | 17 | 12 | 49 |
| **Total** | **35** | **32** | **29** | **33** | **129** |

---

## 11. Versiones de software y librerías utilizadas
- **Entorno de desarrollo (IDE):** Visual Studio Code con extensión **Espressif IDF**
- **Framework / SDK:** **ESP-IDF v5.5** (`idf >= 4.1.0`)
- **Sistema Operativo en Tiempo Real:** **FreeRTOS** (integrado en ESP-IDF)
- **Componentes gestionados (`idf_component.yml`):**
  - `grstat/hdc1080` (`^1.0.2`) — Driver I²C para sensor de temperatura y humedad HDC1080
  - `espressif/ds18b20` (`^0.4.0`) — Driver para sonda de temperatura 1-Wire DS18B20
  - `espressif/onewire_bus` (`*`) — Controlador de bus 1-Wire sobre periférico RMT
- **Librerías nativas de ESP-IDF empleadas:** `driver` (`mcpwm_prelude`, `i2c_master`, `spi_master`, `gpio`, `uart`), `esp_wifi`, `esp_http_server`, `mqtt` (`mqtt_client`), `json` (`cJSON`), `nvs_flash`
- **Servicios externos:** ThingsBoard Cloud (`mqtt.eu.thingsboard.cloud`)
