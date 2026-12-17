#include <led_pixels.h>

/*
 * Inicializa la librería:
 * - Configura Timer2 si es necesario (para el reset entre tramas)
 * - Pone el pin de datos en LOW
 * - Limpia el buffer de pixels (todos en negro)
 */
void InitPixels(void){
	//Configura Timer2 para desbordar cada PIX_RESET_US, pero no genera interrupcion
#ifdef PIX_DELAY_TIMER2
	//Timer2 con divisor 16: cuenta a CLOCK/64
	#ifdef T2_CLK_INTERNAL
	//16F152xx/153xx: Timer2 elige su reloj; sin esto cuenta el pin T2IN
	setup_timer_2(T2_CLK_INTERNAL | T2_DIV_BY_16, PIX_T2_PERIODO - 1, 1);
	#else
	setup_timer_2(T2_DIV_BY_16, PIX_T2_PERIODO - 1, 1);
	#endif
	disable_interrupts(INT_TIMER2);
#endif
	output_low(PIX_PIN);
	LlenarDeColor(0, PIX_NUM_LEDS-1, PIX_NEGRO); //pone todos los pixels en negro
}

/*
 * Parpadea uno o mas leds en un rango de un color y a una velocidad dada
 * Parámetros:
 * n = índice del primer led
 * m = índice del último led
 * x = veces que hay que parpadear
 * c = color
 * ms_h = tiempo de parpadeo encendido
 * ms_l = tiempo de parpadeo apagado
 */
void BlinkPixel(int n, int m, int x, int32 c, int16 ms_hi, int16 ms_lo){
	if(m >= PIX_NUM_LEDS || n > m) return;	//no permito que este fuera de rango
	
	for(int i = 0; i < x; i++){
		//enciendo los leds
		LlenarDeColor(n, m, c);
		MostrarPixels();
		delay_ms(ms_hi);

		//apago los leds
		LlenarDeColor(n, m, PIX_NEGRO);
		MostrarPixels();
		delay_ms(ms_lo);
	}
}

/*
 * Escribe el color RGB en el LED n
 * Parámetros: n = índice, r/g/b = componentes de color
 */
void SetPixelColor(int n, int r, int g, int b){
	if(n < PIX_NUM_LEDS){
		if(Brillo != 0){ //Mirar notas en SetBrightness()
			r = ((long)r * Brillo) >> 8;
			g = ((long)g * Brillo) >> 8;
			b = ((long)b * Brillo) >> 8;
		}
		
		int * p;
		p = &Pixels[n * 3];
		
#ifdef PIX_RGB
		//para led RGB
		*p++ = r;
		*p++ = g;
		*p = b;
#else
		//para leds GRB
		*p++ = g;
		*p++ = r;
		*p = b;
#endif
	}
}

/*
 * Escribe el color en el LED n usando un int32 (formato RGB)
 * Parámetros: n = índice, c = color empaquetado
 */
void SetPixelColor(int n, int32 c){
	if(n < PIX_NUM_LEDS){
		int r = (int)(c >> 16);
		int g = (int)(c >>  8);
		int b = (int)c;
		
		if(Brillo != 0){ //Mirar notas en SetBrightness()
			r = ((long)r * Brillo) >> 8;
			g = ((long)g * Brillo) >> 8;
			b = ((long)b * Brillo) >> 8;
		}
		
		int * p;
		p = &Pixels[n * 3];
		
#ifdef PIX_RGB
		//para led RGB
		*p++ = r;
		*p++ = g;
		*p = b;
#else
		//para leds GRB
		*p++ = g;
		*p++ = r;
		*p = b;
#endif
	}
}

/*
 * Empaqueta los componentes R, G, B en un int32 (formato RGB)
 */
int32 Color32(int r, int g, int b){
	return ((int32)r << 16) | ((int16)g <<  8) | b;
}

/*
 * Devuelve un color de la rueda cromática (0-255)
 * Útil para efectos arcoiris y barridos de color
 */
int32 Wheel(int WheelPos){
	if(WheelPos < 85){
		return Color32(255-WheelPos*3,WheelPos*3,0);
	}else if(WheelPos < 170){
		WheelPos -= 85;
		return Color32(0,255-WheelPos*3,WheelPos*3);
	}else{
		WheelPos -= 170;
		return Color32(WheelPos*3,0,255-WheelPos*3);
	}
}

/*
 * Lee el color actual del LED n (formato int32 RGB)
 */
int32 GetPixelColor(int n){
	if(n < PIX_NUM_LEDS) {
		int ofs = n * 3;
		
#ifdef PIX_RGB
		//para led RGB
		return ((int32)Pixels[ofs] << 16) | ((int32)Pixels[ofs + 1] << 8) | Pixels[ofs + 2];
#else
		//para leds GRB
		return ((int32)Pixels[ofs + 1] << 16) | ((int32)Pixels[ofs] << 8) | Pixels[ofs + 2];
#endif
		
	}

  return 0; //pixel fuera de limites
}

/*
 * Ajusta el brillo de TODOS los leds
 * 0 = completamente apagado, 255 = completamente encendido
 * El brillo no se ve reflejado automaticamente en los leds
 * La proxima llamada a MostrarPixels() actualizara el brillo
 * 
 * Esta funcion genera perdidas de resolucion al aumentar el brillo
 * 
 * No se puede actualizar el brillo al vuelo (mientras se envian los datos)
 * por eso hay que hacerlo previamente diractamente sobre la RAM, lo que
 * modifica permanentemente los datos de color
 * 
 * Si quisieramos modificar el brillo sin perdida de datos necesitariamos
 * otro array con la informacion de todos los leds. En este array estaria
 * la informacion de color sin modificar, y el array que se envia es el que
 * tiene aplicados los ajustes de brillo. De esta manera los ajustes de brillo
 * se harian teniendo en cuenta el array con los colores, pero no se
 * sobreescribirian los valores reales
 * 
 * El valor de brillo almacenado es diferente al valor asignado. De esta manera
 * se optimizan las instrucciones de escalado. La variable "brightness" es un INT.
 * 0 = maximo brillo, 1 = minimo brillo (off), 255 = uno menos a maximo brillo.
 */
void CambiarBrillo(int b){
	int NuevoBrillo = b + 1;
	
	//solo cambiamos el brillo si el nuevo valor es diferente al antiguo
	if(NuevoBrillo != Brillo){
		int Val;							//valor de color, solo es una parte del R/G/B
		int *ptr = Pixels;					//puntero a el array de pixels
		int BrilloAnterior = Brillo - 1;	//brillo anterior (real, de 0 a 255)
		long Escala;						//escala, se multiplicn todos los valores por esta escala
		
		if(BrilloAnterior == 0)
			Escala = 0;						//evitamos division entre 0
		else if (b == 255)
			Escala = 65535 / BrilloAnterior;
		else 
			Escala = (((long)NuevoBrillo << 8) - 1) / BrilloAnterior;
		
		for(int i=0; i<PIX_NUM_BYTES; i++) {
			Val = *ptr;
			*ptr = (Val * Escala) >> 8;
			*ptr++;
		}
		
		Brillo = NuevoBrillo;
	}
}

/*
 * Rellena un rango de LEDs con un color
 * Parámetros: from = primer LED, to = último LED, c = color (int32 RGB)
 * No actualiza los LEDs hasta llamar a MostrarPixels()
 */
void LlenarDeColor(int from, int to, int32 c){
int i;
	
	for(i = from; i<=to; i++){
		SetPixelColor(i, c);
	}
}

/*
 * Envía el buffer de colores por el pin de datos
 * Deshabilita interrupciones durante la transmisión
 * Rutinas de transmisión:
 *   - 400KHz disponible en 16, 24, 32 y 48MHz (principalmente para WS2811)
 *   - 800KHz solo en 32/48MHz (recomendado para WS2812/WS2812B)
 *   - WS2812/WS2812B pueden no funcionar correctamente a 400KHz
 */
void MostrarPixels(void){
short GIEval;		//Valor de GIE
int i;				//Loop

	GIEVal = GIE;	//Guardo valor de global interrupt enable
	GIE = 0;		//Deshabilito interrupciones
	
	i = PIX_NUM_BYTES;	//Numero de bytes a enviar
	
#ifdef PIX_DELAY_TIMER2
	//Espero a que haya transcurrido el tiempo de reset antes de volver a enviar
	while(TMR2IF == FALSE){delay_cycles(1);}
#endif

	//Apunto FSR0 al inicio de mis bytes
	FSR0L = Pixels;
	FSR0H = Pixels >> 8;

	//PIC18: el compilador traduce if(!bit_test(INDF0, n)) output_low() como
	//BTFSC + BRA + BCF: ocupa 3 ciclos en los dos casos y baja el pin un ciclo mas
	//tarde que en PIC16 (BTFSS + BCF, 2 ciclos). Se quita ese ciclo de la espera
	//de antes del if. La rutina de 16/32MHz no tiene espera antes del if: en PIC18
	//usa BTFSS + BCF en ensamblador (ASIS, para que CCS no anada un MOVLB).
	//Al final de cada byte el PIC18 incrementa FSR0 entero (MOVF POSTINC0) y no
	//necesita los cambios de banco del PIC16: PIX_SOLO_PIC18(n) completa el bit 0.
#if getenv("BITS_PER_INSTRUCTION") == 16
	#define PIX_ESPERA_IF(n)		delay_cycles((n) - 1)
	#define PIX_SOLO_PIC18(n)		delay_cycles(n)
#else
	#define PIX_ESPERA_IF(n)		delay_cycles(n)
	#define PIX_SOLO_PIC18(n)
#endif

	//esta instruccion es para que el compilador se mueva al banco correcto antes de
	//empezar con el envio de datos
	output_low(PIX_PIN);

#if getenv("CLOCK") == 48000000
// ==================== ENVIO DE DATOS A 48MHZ ====================

#ifdef PIX_800KHZ
//Envio de datos a 800Khz (48Mhz clock)
//15 instrucciones por cada bit: HHHHHxxxxxLLLLL
//OUT instructions:              ^    ^    ^      (T=0,5,10)
//Para bit 0: T0H=5*83.33ns=416ns, T0L=10*83.33ns=833ns
//Para bit 1: T1H=10*83.33ns=833ns, T1L=5*83.33ns=416ns



SendByte48_800:				//Clk	Instr   Tiempo
	//bit7 ---
	output_high(PIX_PIN);	//0		1       83.33ns
	PIX_ESPERA_IF(2);		//1-3	3       250ns
	if(!bit_test(INDF0, 7))	//4		1       83.33ns
		output_low(PIX_PIN);//5		1       83.33ns
	delay_cycles(5);		//6-9	4       333.33ns
	output_low(PIX_PIN);	//10	1       83.33ns
	delay_cycles(4);		//11-14	4       333.33ns
	
	//bit6 ---
	output_high(PIX_PIN);	//0		1       83.33ns
	PIX_ESPERA_IF(2);		//1-3	3       250ns
	if(!bit_test(INDF0, 6))	//4		1       83.33ns
		output_low(PIX_PIN);//5		1       83.33ns
	delay_cycles(5);		//6-9	4       333.33ns
	output_low(PIX_PIN);	//10	1       83.33ns
	delay_cycles(4);		//11-14	4       333.33ns
	
	//bit5 ---
	output_high(PIX_PIN);	//0		1       83.33ns
	PIX_ESPERA_IF(2);		//1-3	3       250ns
	if(!bit_test(INDF0, 5))	//4		1       83.33ns
		output_low(PIX_PIN);//5		1       83.33ns
	delay_cycles(5);		//6-9	4       333.33ns
	output_low(PIX_PIN);	//10	1       83.33ns
	delay_cycles(4);		//11-14	4       333.33ns
	
	//bit4 ---
	output_high(PIX_PIN);	//0		1       83.33ns
	PIX_ESPERA_IF(2);		//1-3	3       250ns
	if(!bit_test(INDF0, 4))	//4		1       83.33ns
		output_low(PIX_PIN);//5		1       83.33ns
	delay_cycles(5);		//6-9	4       333.33ns
	output_low(PIX_PIN);	//10	1       83.33ns
	delay_cycles(4);		//11-14	4       333.33ns
	
	//bit3 ---
	output_high(PIX_PIN);	//0		1       83.33ns
	PIX_ESPERA_IF(2);		//1-3	3       250ns
	if(!bit_test(INDF0, 3))	//4		1       83.33ns
		output_low(PIX_PIN);//5		1       83.33ns
	delay_cycles(5);		//6-9	4       333.33ns
	output_low(PIX_PIN);	//10	1       83.33ns
	delay_cycles(4);		//11-14	4       333.33ns
	
	//bit2 ---
	output_high(PIX_PIN);	//0		1       83.33ns
	PIX_ESPERA_IF(2);		//1-3	3       250ns
	if(!bit_test(INDF0, 2))	//4		1       83.33ns
		output_low(PIX_PIN);//5		1       83.33ns
	delay_cycles(5);		//6-9	4       333.33ns
	output_low(PIX_PIN);	//10	1       83.33ns
	delay_cycles(4);		//11-14	4       333.33ns
	
	//bit1 ---
	output_high(PIX_PIN);	//0		1       83.33ns
	PIX_ESPERA_IF(2);		//1-3	3       250ns
	if(!bit_test(INDF0, 1))	//4		1       83.33ns
		output_low(PIX_PIN);//5		1       83.33ns
	delay_cycles(5);		//6-9	4       333.33ns
	output_low(PIX_PIN);	//10	1       83.33ns
	delay_cycles(4);		//11-14	4       333.33ns
	
	//bit0 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 0))	//3		1
		output_low(PIX_PIN);//4		1
	
#asm
	DECFSZ	i, F			//5		1	decrementar contador de bytes enviados, si es cero salta 1 -> listo.
	GOTO	Salto48_800		//6-7	2	salta 1 instruccion
	GOTO	Listo48_800		//6-7	2	todo enviado. Salir
#endasm

Salto48_800:
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	MOVF	POSTINC0, W		//8		1	incrementar puntero (PIC18: FSR0 entero, 1 ciclo)
	#endasm
#else
	FSR0L++;				//8		1	incrementar puntero
#endif
	PIX_SOLO_PIC18(2);		//		PIC18: T1H del bit 0 igual que en PIC16
	output_low(PIX_PIN);	//9		1
	PIX_SOLO_PIC18(1);		//		PIC18: bit 0 de 15 ciclos
	goto SendByte48_800;	//10-11	2	vuelve al principio

Listo48_800:
	output_low(PIX_PIN);	//8
	delay_cycles(4);		//6		3
	//Fin de transmision

#else
//Envio de datos a 400Khz (48Mhz clock)
//30 ciclos por bit de 83.33ns = 2.5us (400KHz)
//T0H = 6 ciclos = 500ns  (WS2811: 500ns +-150ns)
//T1H = 15 ciclos = 1.25us (WS2811: 1.2us +-150ns)
//El control del bucle se hace con la linea ya en bajo, despues del bit 0.

SendByte48_400:				//Clk
	//bit7 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 7))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	delay_cycles(14);		//16-29
	
	//bit6 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 6))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	delay_cycles(14);		//16-29
	
	//bit5 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 5))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	delay_cycles(14);		//16-29
	
	//bit4 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 4))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	delay_cycles(14);		//16-29
	
	//bit3 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 3))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	delay_cycles(14);		//16-29
	
	//bit2 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 2))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	delay_cycles(14);		//16-29
	
	//bit1 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 1))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	delay_cycles(14);		//16-29
	
	//bit0 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(4);		//1-4
	if(!bit_test(INDF0, 0))	//5
		output_low(PIX_PIN);//6		T0H = 6 ciclos
	delay_cycles(8);		//7-14
	output_low(PIX_PIN);	//15		T1H = 15 ciclos
	
#asm
	DECFSZ	i, F			//decrementar contador de bytes, si es cero salta -> listo
	GOTO	Salto48_400
	GOTO	Listo48_400
#endasm
Salto48_400:
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	MOVF	POSTINC0, W		//incremento puntero (PIC18: FSR0 entero, 1 ciclo)
	#endasm
#else
	FSR0L++;				//incremento puntero
#endif
	delay_cycles(6);		//completa el bit 0 hasta 30 ciclos
	PIX_SOLO_PIC18(2);
	goto SendByte48_400;	//vuelve al principio

Listo48_400:
	//Fin de transmision, la linea ya esta en bajo

#endif	//Fin de envio de datos a 48Mhz

#elif getenv("CLOCK") == 24000000
// ==================== ENVIO DE DATOS A 24MHZ (400KHZ) ====================
//15 instrucciones por cada bit: HHHHxxxxxxLLLLLL
//OUT instructions:              ^   ^     ^      (T=0,4,9)
//1 ciclo = 166.667ns, por lo que:
//T0H = 4 ciclos = 666.67ns (WS2811 spec: 500ns±150ns)
//T1H = 9 ciclos = 1.5us (WS2811 spec: 1.2us±150ns)
//T0L = 11 ciclos = 1.833us
//T1L = 6 ciclos = 1us
//Total = 2.5us por bit = 400KHz

SendByte24_400:				//Clk	Instr
	//bit7 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 7))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	delay_cycles(5);		//10-14	5
	
	//bit6 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 6))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	delay_cycles(5);		//10-14	5
	
	//bit5 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 5))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	delay_cycles(5);		//10-14	5
	
	//bit4 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 4))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	delay_cycles(5);		//10-14	5
	
	//bit3 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 3))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	delay_cycles(5);		//10-14	5
	
	//bit2 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 2))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	delay_cycles(5);		//10-14	5
	
	//bit1 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 1))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	delay_cycles(5);		//10-14	5
	
	//bit0 ---
	output_high(PIX_PIN);	//0		1
	PIX_ESPERA_IF(2);		//1-2	2
	if(!bit_test(INDF0, 0))	//3		1
		output_low(PIX_PIN);//4		1
	delay_cycles(4);		//5-8	4
	output_low(PIX_PIN);	//9		1
	
#asm
	DECFSZ	i, F			//10	1	decrementar contador de bytes enviados
	GOTO	Salto24_400		//11	2	salta 1 instruccion
	GOTO	Listo24_400		//12	2	todo enviado. Salir
#endasm
Salto24_400:
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	MOVF	POSTINC0, W		//13	1	incrementar puntero (PIC18: FSR0 entero, 1 ciclo)
	#endasm
#else
	FSR0L++;				//13	1	incrementar puntero
#endif
	delay_cycles(1);		//14	1
	goto SendByte24_400;	//0		2	vuelve al principio

Listo24_400:	
	delay_cycles(4);		//13-14	2
	//Fin de transmision

#elif (defined(PIX_800KHZ) || (getenv("CLOCK") == 16000000))
// ==================== ENVIO DE DATOS A 32MHZ/16MHZ ====================
//Envio de datos a 800KHz (32MHz clock) o a 400KHz (16MHz clock)
//La secuencia de instrucciones es la misma en ambos casos
//10 instrucciones por cada bit: HHxxxxxLLL
//OUT instructions:              ^ ^    ^   (T=0,2,7)
//Para 32MHz (800KHz):
//1 ciclo = 125ns, por lo que:
//T0H = 3 ciclos = 375ns
//T0L = 7 ciclos = 875ns
//T1H = 7 ciclos = 875ns 
//T1L = 3 ciclos = 375ns
//Total = 1.25us por bit = 800KHz

//Para 16MHz (400KHz):
//1 ciclo = 250ns, por lo que:
//T0H = 2 ciclos = 500ns (WS2811 spec: 500ns±150ns)
//T1H = 7 ciclos = 1.75us (WS2811 spec: 1.2us±150ns)
//Total = 2.5us por bit = 400KHz

SendByte1:					//Clk	Instr
	//bit7 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 7			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 7))	//1		1
		output_low(PIX_PIN);//2		1
#endif
	delay_cycles(4);		//3-6	4
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8-9	2
	
	//bit6 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 6			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 6))	//1		1
		output_low(PIX_PIN);//2		1
#endif
	delay_cycles(4);		//3-6	4
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8-9	2
	
	//bit5 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 5			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 5))	//1		1
		output_low(PIX_PIN);//2		1
#endif
	delay_cycles(4);		//3-6	4
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8-9	2
	
	//bit4 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 4			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 4))	//1		1
		output_low(PIX_PIN);//2		1
#endif
	delay_cycles(4);		//3-6	4
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8-9	2
	
	//bit3 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 3			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 3))	//1		1
		output_low(PIX_PIN);//2		1
#endif
	delay_cycles(4);		//3-6	4
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8-9	2
	
	//bit2 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 2			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 2))	//1		1
		output_low(PIX_PIN);//2		1
#endif
	delay_cycles(4);		//3-6	4
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8-9	2
	
	//bit1 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 1			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 1))	//1		1
		output_low(PIX_PIN);//2		1
#endif
	delay_cycles(4);		//3-6	4
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8-9	2
	
	//bit0 ---
	output_high(PIX_PIN);	//0		1
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	BTFSS	INDF0, 0			//1		1
	BCF	PIX_PIN / 8 + 9, PIX_PIN % 8	//2		1
	#endasm
#else
	if(!bit_test(INDF0, 0))	//1		1
		output_low(PIX_PIN);//2		1
#endif
#asm
	DECFSZ	i, F			//3		1	decrementar contador de bytes enviados, si es cero salta 1 -> listo.
	GOTO	Salto1			//4		2	salta 1 instruccion (no me deja usar GOTO $+2 ni BRA 2 ¿?)
	GOTO	Listo1			//5		2	todo enviado. Salir
#endasm
Salto1:
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	MOVF	POSTINC0, W		//6		1	incremento puntero (PIC18: FSR0 entero, 1 ciclo)
	#endasm
#else
	FSR0L++;				//6		1	incremento puntero
#endif
	output_low(PIX_PIN);	//7		1	PIN = LOW
	goto SendByte1;			//8		2	vuelve al principio

Listo1:	
	output_low(PIX_PIN);	//7		1
	delay_cycles(2);		//8		2
	//Fin de transmision
	
#else
//Envio de datos a 400Khz (32Mhz clock)
//20 ciclos por bit de 125ns = 2.5us (400KHz)
//T0H = 4 ciclos = 500ns  (WS2811: 500ns +-150ns)
//T1H = 10 ciclos = 1.25us (WS2811: 1.2us +-150ns)
//El control del bucle se hace con la linea ya en bajo, despues del bit 0, asi
//que el ultimo bit de cada byte es un poco mas largo (no afecta a los LEDs).

SendByte2:					//Clk
	//bit7 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 7))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	delay_cycles(9);		//11-19
	
	//bit6 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 6))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	delay_cycles(9);		//11-19
	
	//bit5 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 5))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	delay_cycles(9);		//11-19
	
	//bit4 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 4))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	delay_cycles(9);		//11-19
	
	//bit3 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 3))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	delay_cycles(9);		//11-19
	
	//bit2 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 2))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	delay_cycles(9);		//11-19
	
	//bit1 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 1))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	delay_cycles(9);		//11-19
	
	//bit0 ---
	output_high(PIX_PIN);	//0
	PIX_ESPERA_IF(2);		//1-2
	if(!bit_test(INDF0, 0))	//3
		output_low(PIX_PIN);//4		T0H = 4 ciclos
	delay_cycles(5);		//5-9
	output_low(PIX_PIN);	//10		T1H = 10 ciclos
	
#asm
	DECFSZ	i, F			//decrementar contador de bytes, si es cero salta -> listo
	GOTO	Salto2
	GOTO	Listo2
#endasm
Salto2:
#if getenv("BITS_PER_INSTRUCTION") == 16
	#asm ASIS
	MOVF	POSTINC0, W		//incremento puntero (PIC18: FSR0 entero, 1 ciclo)
	#endasm
#else
	FSR0L++;				//incremento puntero
#endif
	delay_cycles(1);		//completa el bit 0 hasta 20 ciclos
	PIX_SOLO_PIC18(2);
	goto SendByte2;			//vuelve al principio

Listo2:
	//Fin de transmision, la linea ya esta en bajo

#endif	//Fin de envio de datos a 400Khz	//Fin de envio de datos a 24MHz

#ifdef PIX_DELAY_TIMER2
	//La demora de reset se genera con el Timer2
	TMR2 = 0;			//Reinicio contador de Timer2
	TMR2IF = FALSE;		//Quito flag de interrupcion
#else
	//La demora de reset se genera con un delay
	//en tramos de 50uS: un delay_us() de mas de ~250uS genera una subrutina
	//que ocupa mas ROM. i vale 0 aqui, se reutiliza como contador
	for(i = (PIX_RESET_US + 49) / 50; i; i--)
		delay_us(50);
#endif	//Fin de la estructura principal de seleccion de frecuencia

	GIE = GIEval;		//restauro valor de GIE
}
