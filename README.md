# 🚀 LED Pixels Library

¡Bienvenido a la librería **LED Pixels**! Esta biblioteca está diseñada para controlar tiras de LEDs basadas en los drivers **WS2811/WS2812** desde un PIC16F1 a 16, 24, 32 o 48 MHz usando CCS C.

---

## 📘 Índice

1. 🔧 Requisitos y Configuración  
2. ⚙️ Macros y Definiciones  
3. ✨ Funciones Principales  
4. 🎨 Colores Predefinidos  
5. 💡 Ejemplos de Uso  
6. 🛠️ Consejos y Buenas Prácticas  
7. ⏱️ Tiempos medidos  
8. 🔓 Licencia  

---



## 🔧 Requisitos y Configuración

- **Compilador**: CCS C v5.064 o superior.  
- **Optimización**: Es imprescindible máxima optimización (`#pragma opt 9`) para que los timings sean correctos. Si el código no se optimiza, los LEDs pueden no funcionar correctamente.  
- **Frecuencia del PIC**: 16, 24, 32 o 48 MHz.  
  - **400KHz** disponible en todas las frecuencias (principalmente para WS2811).  
  - **800KHz** solo disponible en 32MHz y 48MHz (recomendado para WS2812/WS2812B).  
  - **Advertencia**: WS2812/WS2812B pueden no funcionar correctamente a 400KHz; se recomienda 800KHz y usar 32MHz o 48MHz para estos modelos.  
- **RAM mínima**: `PIX_NUM_LEDS * 3` bytes (máximo 85 LEDs).  
- **I/O rápido**: usar `#use fast_io(a)` para el puerto de datos.  
- **Conexión**:  
  - Pin de datos definido como `PIX_PIN` (ej. `#define PIX_PIN PIN_A0`)  
  - Número de LEDs: `#define PIX_NUM_LEDS 20`  

---

## ⚙️ Macros y Definiciones

```c
#define PIX_NUM_BYTES   (PIX_NUM_LEDS * 3)  // Bytes totales en el buffer
#define PIX_NEGRO       0x000000            // Color negro
#define PIX_ROJO        0xFF0000            // Rojo
#define PIX_NARANJA     0xFF6A00            // Naranja
#define PIX_AMARILLO    0x7D7D00            // Amarillo
#define PIX_VERDE       0x00FF00            // Verde
#define PIX_CELESTE     0x1284A5            // Celeste
#define PIX_AZUL        0x0000FF            // Azul
#define PIX_FUCSIA      0xFF005A            // Fucsia
#define PIX_VIOLETA     0xAC00FF            // Violeta
#define PIX_BLANCO      0xFFFFFF            // Blanco

// Opciones de configuración (activar con #define):
// - PIX_400KHZ         : transmisión a 400 kHz (principalmente WS2811; WS2812/WS2812B pueden no funcionar)
// - PIX_RGB            : orden de bytes RGB (por defecto GRB)
// - PIX_DELAY_TIMER2   : usar Timer2 para el tiempo de reset (no bloquea)
// - PIX_RESET_US       : tiempo en bajo entre tramas, por defecto 300 µs
```

El tiempo de reset por defecto es de **300 µs** porque los WS2812B actuales
necesitan más de 280 µs para mostrar los datos; los WS2811 y WS2812 antiguos se
conforman con 50 µs (`#define PIX_RESET_US 50`). Se redondea a múltiplos de
50 µs; la espera se hace en tramos de 50 µs para no añadir una subrutina de
retardo (la librería ocupa 7 palabras más que la versión 0.3.2). Con `PIX_DELAY_TIMER2` el
máximo es de unos 340 µs a 48 MHz.

---

## ✨ Funciones Principales

- `void InitPixels(void)`: Inicializa hardware, timer (opcional), pone pin LOW y limpia los LEDs.  
- `void SetPixelColor(int n, int r, int g, int b)`: Escribe color RGB en el LED número `n`.  
- `void SetPixelColor(int n, int32 c)`: Igual que la anterior, pero con color empaquetado en 32 bits.  
- `int32 Color32(int r, int g, int b)`: Empaqueta R, G, B en un entero de 32 bits.  
- `int32 Wheel(int pos)`: Devuelve un color desde una “rueda” cromática (0–255). Útil para hacer barridos de colores o arcoiris sin cálculos.
- `int32 GetPixelColor(int n)`: Lee el color actual del LED `n` (en RGB).  
- `void CambiarBrillo(int b)`: Ajusta el brillo global (0–255). Esta funcion es "destructiva" ya que modifica el color almacenado sin posibilidad de recuperar el original.  
- `void LlenarDeColor(int from, int to, int32 c)`: Rellena un rango de LEDs con un color.  
- `void MostrarPixels(void)`: Envía el buffer por el pin de datos y deshabilita interrupciones durante la transmisión.  

---

## 🎨 Colores Predefinidos

Utiliza los macros `PIX_ROJO`, `PIX_VERDE`, etc., o crea tus propios colores:

```c
int32 miColor = Color32(128, 64, 255);  // Morado suave
SetPixelColor(0, miColor);
```

---

## 💡 Ejemplos de Uso

```c
#include <led_pixels.h>

// Defines: PIX_PIN, PIX_NUM_LEDS, opcionales PIX_RGB, PIX_400KHZ...

void main() {
    // Configuración del PIC
    #use fast_io(a)
    set_tris_a(0x00);

    InitPixels();                 // Inicializa librería
    LlenarDeColor(0, PIX_NUM_LEDS-1, PIX_AZUL);
    CambiarBrillo(128);           // 50% de brillo
    MostrarPixels();              // Actualiza LEDs

    // Efecto “rainbow”
    for(int i=0; i<255; i++) {
        LlenarDeColor(0, PIX_NUM_LEDS-1, Wheel(i));
        MostrarPixels();
        delay_ms(20);
    }

    while(TRUE);
}
```

---


## 🛠️ Consejos y Buenas Prácticas

- **Interrupciones**: al enviar datos se deshabilitan interrupciones; evítalas durante `MostrarPixels()`.  
- **Brillo**: `CambiarBrillo()` reasigna valores en RAM, provocando pérdida de resolución. Para brillo dinámico sin pérdida, mantén un buffer “original” y uno “modificado”.  
- **Tiempos y compatibilidad**: asegúrate de usar FAST_IO, y comprueba los delays si cambias la frecuencia del CPU.  
- **Compatibilidad de velocidad**:  
  - 400KHz: seguro para WS2811 en cualquier frecuencia soportada.  
  - 800KHz: solo en 32MHz y 48MHz, recomendado para WS2812/WS2812B.  
  - WS2812/WS2812B pueden no funcionar correctamente a 400KHz.  

---

## ⏱️ Tiempos medidos

Medidos sobre el código compilado (CCS 5.118) con un intérprete del PIC16F1 que
cuenta ciclos; los de 32 MHz, también en un PIC16F1825 con analizador lógico.
Todos los modos envían bien 85 LEDs.

| Reloj / velocidad | Alto del 0 | Alto del 1 | Periodo de bit |
|---|---|---|---|
| 48 MHz / 800 kHz | 333 ns | 833 ns | 1,25 µs |
| 32 MHz / 800 kHz | 250 ns | 875 ns | 1,25 µs |
| 48 MHz / 400 kHz | 500 ns | 1,25 µs | 2,5 µs |
| 32 MHz / 400 kHz | 500 ns | 1,25 µs | 2,5 µs |
| 24 MHz / 400 kHz | 667 ns | 1,5 µs | 2,5 µs |
| 16 MHz / 400 kHz | 500 ns | 1,75 µs | 2,5 µs |

El último bit de cada byte es algo más largo (el bucle se ejecuta con la línea
en bajo), lo que no afecta a los LEDs.

En PIC18 (comprobado con el contador de ciclos en un 18F24K50) los tiempos son
los mismos de la tabla. CCS traduce allí el `if(!bit_test(...)) output_low()`
del bucle con una instrucción más que en PIC16, y la librería lo compensa sola
según la familia (`getenv("BITS_PER_INSTRUCTION")`). Hace falta `#use fast_io`
en el puerto del pin, igual que en PIC16.

---

## 🔓 Licencia

Esta librería es **software libre** bajo **GNU GPL**. Puedes modificarla y redistribuirla conforme a http://www.gnu.org/licenses/gpl.html.

---

¡Gracias por usar **LED Pixels**! 🌟
