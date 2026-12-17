// Es imprescindible máxima optimización para timings precisos en WS281x
#pragma opt 9

/* 
 * File:   led_pixels.h
 * Author: Martin
 *
 * Created on 23 de enero de 2017, 20:52
 */

/* ------------------------------- INFORMACION --------------------------------
 * IMPORTANTE: Esta librería requiere máxima optimización del compilador CCS C.
 * Se fuerza con #pragma opt 9. Si no se optimiza, los tiempos de transmisión
 * pueden ser incorrectos y los LEDs no funcionarán bien.
 *
 * Revisa que el compilador no esté en modo debug ni con optimización baja.
 * ----------------------------------------------------------------------------
 * 
 *					WS2811 / WS2812 LED DRIVER
 * 
 * Libreria creada por Martin Andersen para IDEAA Lab el 14/abr/2014
 * Usando compilador CCS v5.064
 * 
 * <http://www.martinandersen.es> / <http://www.ideaalab.com>
 * 
 * Informacion relevante sobre conexionado, funcionamiento y consejos en:
 * <https://learn.adafruit.com/adafruit-neopixel-uberguide/overview>
 * 
 * Basada en libreria Neo_Pixel de Adafruit:
 * <https://github.com/adafruit/Adafruit_NeoPixel>
 * 
 * Rutina de assembler creada con la ayuda del foro TodoPic:
 * <http://www.todopic.com.ar/foros/index.php?topic=42611>
 * 
 * Esta libreria se distribuye como software libre. Se puede modificar
 * y/o redistribuir bajo los terminos de licencia GNU:
 * <http://www.gnu.org/licenses/gpl.html>
 * ---------------------------------------------------------------------------*/

/* -------------------------- INSTRUCCIONES DE USO ----------------------------
 * 
 * Definir el pin a usar con el nombre "PIX_PIN" como #bit, ejemplo:
 * #define PIX_PIN	PIN_A0
 * 
 * Definir la cantidad de LEDs a usar con "PIX_NUM_LEDS":
 * #define PIX_NUM_LEDS	20
 * 
 * Por defecto la libreria envia datos a 800Khz. El modo 400Khz (PIX_400KHZ) es 
 * principalmente para LEDs WS2811. Los WS2812/WS2812B son más sensibles a los 
 * timings y pueden no funcionar correctamente a 400Khz - se recomienda usar
 * 800Khz para WS2812/WS2812B. Para forzar 400Khz (WS2811):
 * #define PIX_400KHZ
 * 
 * Depende del modelo de leds que estemos usando el orden de los colores
 * puede ser RGB o GRB. Para los leds WS2812 el orden es GRB y es el
 * funcionamiento predeterminado. Para leds RGB usar esto:
 * #define PIX_RGB
 * 
 * Entre cada trama de datos la linea tiene que estar en bajo un tiempo de reset:
 * mas de 50uS en WS2811 y WS2812 antiguos, mas de 280uS en WS2812B actuales.
 * Por defecto son 300uS (se redondea a multiplos de 50uS); se puede cambiar con:
 * #define PIX_RESET_US	300
 * Podemos usar un delay,
 * que bloquea la ejecucion del programa o podemos usar el Timer 2 para poder
 * seguir ejecutando instrucciones. Es recomendable usar el Timer 2 para generar
 * el delay y no atascar el programa.
 * La libreria por defecto usa el delay. Si queremos que use el Timer 2
 * declarar la constante "PIX_DELAY_TIMER2":
 * #define PIX_DELAY_TIMER2
 * 
 * Hay que usar FAST_IO para el puerto del pin de datos, si se usa STANDARD_IO
 * se agrega una instruccion extra cada vez que se cambia el pin de estado
 * y esto descontrola los tiempos de envio -> es decir, NO FUNCIONA!
 * #use fast_io(a)
 * ---------------------------------------------------------------------------*/

/* --------------------------------- FUNCIONES --------------------------------
 * 
 * -InitPixels()
 * Inicializa el array de leds
 * 
 * -SetPixelColor(int n, int r, int g, int b)
 * Escribe en el LED (n) el color (r, g, b)
 * 
 * -SetPixelColor(int n, int32 c)
 * Escribe en el LED (n) el color (c)
 * 
 * -Color32(int r, int g, int b)
 * Se le pasan los colores separados y devuelve un color en formato int32
 * 
 * -GetPixelColor(int n)
 * Devuelve el color que hayamos escrito previamente a un LED
 * 
 * -CambiarBrillo(int b)
 * Permite ajustar el brillo de los LEDs sin cambiar su color
 * (esta funcion genera perdida, mirar los comentarios en la funcion)
 * 
 * -LlenarDeColor(int from, int to, int32 c)
 * Llena de un color (c) los pixels comprendidos entre (from) y (to)
 * 
 * -MostrarPixels()
 * Envia la trama de datos a los LEDs. Cualquier otra operacion realizada
 * solo modifica los datos de color >> en la RAM <<, pero hasta que no se utiliza
 * MostrarPixels() no se enviara a los LEDs.
 * CUIDADO se desactivan las interrupciones mientras se envian datos!
 * ---------------------------------------------------------------------------*/

/* --------------------------------- VERSIONES --------------------------------
 * 
 * v0.4 (16/Diciembre/2026)
 * -32MHz a 400KHz: el bit 0 de cada byte salia con el valor del bit 7, el
 * periodo era de 2.12us en vez de 2.5us y la linea podia quedar en alto al
 * terminar. Ahora: 500ns / 1.25us / 2.5us
 * -48MHz a 400KHz: no compilaba y la rutina en ensamblador escribia en RAM de
 * Pixels. Se sustituye por una rutina en C con los mismos tiempos que a 32MHz
 * -Ya no hacen falta PIX_ASM_PORT ni PIX_ASM_BIT, solo PIX_PIN
 * -GetPixelColor devolvia el color mal (desbordaba al desplazar un int8 y
 * en GRB cambiaba rojo y verde)
 * -Tiempo de reset entre tramas configurable con PIX_RESET_US, por defecto
 * 300us (WS2812B actuales piden mas de 280us)
 * 
 * v0.3.2 (24/Mayo/2017)
 * -Se incluye la funcion Wheel
 * 
 * v0.3.1 (15/Mayo/2017)
 * -se suprime el numero de version del nombre del archivo .c y .h, ahora
 * el control de versiones se hace con GIT
 * -se añade codigo de ejemplo en la carpeta demo
 * 
 * v0.3 (23/Enero/2017)
 * -Se divide la libreria en un archivo .c y otro .h
 * -Se documenta mejor y se estandariza la forma de presentar los datos
 * -Se corrige la funcion SetBrightness(CambiarBrillo) que no funcionaba ¿?
 * -Se cambian nombres a algunas funciones y variables
 * -Se crea la funcion LlenarDeColor
 * -Se cambia la forma de usar el pin de datos
 * 
 * v0.2 (21/Abril/2014)
 * -Mejor manejo de la memoria
 * -Se añade posibilidad de  enviar datos a 400Khz o 800Khz
 * 
 * v0.1 (14/Abril/2014)
 * -Primera version
 * -------------------------------------------------------------------------- */

#ifndef LED_PIXELS_H
#define	LED_PIXELS_H

/* COMPROBACIONES DE COMPATIBILIDAD */
#if getenv("VERSION")<5.064
	//Libreria creada con compilador CCS v5.064
	//Para versiones anteriores comprobar que el codigo
	//generado se adecua a los tiempos requeridos
   #warning "Compilador antiguo, comprueba que el codigo generado es valido"
#endif

//si no se ha definido PIX_400KHZ funciona a 800KHZ por defecto
#if !defined(PIX_400KHZ) && !defined(PIX_800KHZ)
#define PIX_800KHZ
#endif


#if (getenv("CLOCK") == 48000000) || (getenv("CLOCK") == 32000000) || (getenv("CLOCK") == 24000000) || (getenv("CLOCK") == 16000000)
	//PIC corriendo a 16, 24, 32 o 48MHz
	//Soporta 400KHz en todas (WS2811). 800KHz solo en 32/48MHz (WS2812/WS2812B)
	#if defined(PIX_800KHZ) && ((getenv("CLOCK") == 24000000) || (getenv("CLOCK") == 16000000))
		#error "A 16MHz y 24MHz solo puede enviar datos a 400KHz (WS2811). Para WS2812/WS2812B usar 32MHz o 48MHz (800KHz)"
	#endif
	#if defined(PIX_400KHZ)
		#warning "Modo 400KHz: probado con WS2811. WS2812/WS2812B pueden no funcionar correctamente a 400KHz; se recomienda 800KHz y usar 32MHz o 48MHz para WS2812/WS2812B."
	#endif
#else
	#warning "Velocidad no probada. Velocidades soportadas: 16MHz, 24MHz, 32MHz, 48MHz"
#endif

#ifndef PIX_PIN
	#error "ERROR: PIX_PIN no definido"
#endif

//Tiempo en bajo entre tramas para que los LEDs muestren los datos (reset).
//WS2811 y WS2812 antiguos piden mas de 50us; WS2812B actuales, mas de 280us.
#ifndef PIX_RESET_US
	#define PIX_RESET_US	300
#endif

#ifdef PIX_DELAY_TIMER2
	//Cuentas de Timer2 (divisor 16, cuenta a CLOCK/64) para PIX_RESET_US
	#define PIX_T2_PERIODO	((getenv("CLOCK") / 64000) * PIX_RESET_US / 1000)
	#if PIX_T2_PERIODO > 256
		#error "PIX_RESET_US demasiado largo para Timer2 a esta velocidad"
	#endif
#endif

#ifndef PIX_NUM_LEDS
	#error "PIX_NUM_LEDS no definido"
#else
	#if PIX_NUM_LEDS > 85
		//Solo podemos usar un maximo de 85 leds.
		//Cada led usa 3 bytes, y nuestro contador de envio es un INT
		#error "PIX_NUM_LEDS tiene que ser 85 como maximo"
	#elif (PIX_NUM_LEDS*3) > getenv("RAM")
		#error "Tu PIC no tiene suficiente RAM para tantos LEDs"
	#endif
#endif

/* REGISTROS */
#byte INDF0	= getenv("SFR:INDF0")
#byte FSR0L	= getenv("SFR:FSR0L")
#byte FSR0H	= getenv("SFR:FSR0H")
#if getenv("BITS_PER_INSTRUCTION") == 16
#byte POSTINC0	= getenv("SFR:POSTINC0")	//PIC18: lee INDF0 e incrementa FSR0 (16 bits)
#endif
#if getenv("SFR_VALID:T2TMR") == 1
#byte TMR2	= getenv("SFR:T2TMR")	//16F152xx/153xx: Timer2 se llama T2TMR
#else
#byte TMR2	= getenv("SFR:TMR2")
#endif
#bit GIE	= getenv("BIT:GIE")
#bit TMR2IF	= getenv("BIT:TMR2IF")

/* DEFINES */
#define PIX_NUM_BYTES	(PIX_NUM_LEDS * 3)

/* COLORES BASICOS */
//¡¡¡ Los colores cambian segun el voltaje que se aplique a los LEDs !!!
#define PIX_NEGRO		0x000000	//negro
#define PIX_ROJO		0xFF0000	//rojo
#define PIX_NARANJA		0xFF6A00	//naranja
#define PIX_AMARILLO	0x7D7D00	//amarillo
#define PIX_VERDE		0x00FF00	//verde
#define PIX_CELESTE		0x1284A5	//celeste
#define PIX_AZUL		0x0000FF	//azul
#define PIX_FUCSIA		0xFF005A	//fucsia
#define PIX_VIOLETA		0xAC00FF	//violeta
#define PIX_BLANCO		0xFFFFFF 	//blanco

/* VARIABLES */
int Pixels[PIX_NUM_BYTES];	//Array donde se guardan los valores de los leds
int Brillo = 0;				//Permite ajustar el brillo sin modificar el color

/* PROTOTIPOS */
void InitPixels(void);
void SetPixelColor(int n, int r, int g, int b);
void SetPixelColor(int n, int32 c);
int32 Color32(int r, int g, int b);
int32 Wheel(int WheelPos);
void CambiarBrillo(int b);
void LlenarDeColor(int from, int to, int32 c);
void MostrarPixels(void);

#endif	/* LED_PIXELS_H */

