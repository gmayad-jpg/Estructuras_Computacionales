
#include "stm32l476xx.h"

/********************************************************
 * PROYECTO: Detector de metales
 * MATERIA: Estructuras Computacionales
 * TARJETA: STM32 NUCLEO-L476RG
 * ENTORNO: Visual Studio Code - PlatformIO
 * FRAMEWORK: CMSIS
 *
 * PERIFERICOS:
 * - Sensor inductivo LJ12A-4-Z/BY
 * - Pantalla LCD1602A
 * - Buzzer de la Multifunction Shield
 ********************************************************/


/********************************************************
 * ETAPA 1: DEFINICION DE PINES Y CONSTANTES
 ********************************************************/

// Sensor inductivo conectado al pin PB4 (D5).
#define SENSOR_PIN 4U

// Pin PB6 correspondiente al LED D4 de la shield.
#define LED_PIN 6U
// Pin del servomotor: PB10 (D6).
#define SERVO_PIN 10U

// Frecuencia de la señal PWM.
#define SERVO_FRECUENCIA 50U

// Duracion del periodo PWM en microsegundos.
#define SERVO_PERIODO 20000U

// Anchos de pulso iniciales del servomotor.
// Anchos de pulso para servo de rotacion continua.
#define SERVO_DETENIDO 1500U
#define SERVO_AVANCE   1300U
#define SERVO_RETROCESO 1700U

// Tiempo de movimiento en milisegundos.
#define SERVO_TIEMPO_GIRO 300U

// Pines de control de la pantalla LCD.
#define LCD_RS 10U    // PA10
#define LCD_E   7U    // PC7

// Pines de datos de la pantalla LCD.
#define LCD_D4  9U    // PB9
#define LCD_D5  8U    // PB8
#define LCD_D6  1U    // PC1
#define LCD_D7  0U    // PC0

// Variable que indica un cambio de estado del sensor.
volatile uint8_t evento_sensor = 0;

// Contador de tiempo en milisegundos.
volatile uint32_t milisegundos = 0;


/********************************************************
 * ETAPA 2: CONFIGURACION DE LOS RELOJES
 ********************************************************/

void configurar_relojes(void)
{
    /*
     * RCC administra los relojes internos.
     * Habilitamos los puertos GPIOA, GPIOB y GPIOC
     * para poder utilizar sus registros.
     */

    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN |
                    RCC_AHB2ENR_GPIOBEN |
                    RCC_AHB2ENR_GPIOCEN;
    // Habilitar el reloj del temporizador TIM2.
    RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;

    // Asegurar que los relojes fueron habilitados.
    (void)RCC->AHB2ENR;

    /*
     * Habilitar el reloj de SYSCFG.
     * Este periferico permite asociar los GPIO
     * con las interrupciones externas EXTI.
     */

    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    (void)RCC->APB2ENR;
}


/********************************************************
 * ETAPA 3: CONFIGURACION DEL TEMPORIZADOR SYSTICK
 ********************************************************/

void configurar_systick(void)
{
    // Actualizar la frecuencia del procesador.
    SystemCoreClockUpdate();

    /*
     * Configurar SysTick para generar una
     * interrupcion cada milisegundo.
     */

    SysTick_Config(SystemCoreClock / 1000U);
}


// Rutina ejecutada automaticamente cada milisegundo.
void SysTick_Handler(void)
{
    milisegundos++;
}


// Funcion para generar retardos en milisegundos.
void delay_ms(uint32_t tiempo)
{
    // Guardar el instante inicial.
    uint32_t inicio = milisegundos;

    // Esperar hasta completar el tiempo solicitado.
    while ((uint32_t)(milisegundos - inicio) < tiempo)
    {
        __NOP();
    }
}


/********************************************************
 * ETAPA 4: FUNCIONES GENERALES DE LOS GPIO
 ********************************************************/

void configurar_salida(GPIO_TypeDef *puerto,
                       uint32_t pin)
{
    /*
     * Registro MODER:
     *
     * 00 = Entrada digital
     * 01 = Salida digital
     * 10 = Funcion alternativa
     * 11 = Modo analogico
     */

    // Limpiar los dos bits correspondientes al pin.
    puerto->MODER &= ~(3U << (2U * pin));

    // Configurar el pin como salida digital.
    puerto->MODER |= (1U << (2U * pin));

    // Configurar salida Push-Pull.
    puerto->OTYPER &= ~(1U << pin);

    // Configurar velocidad baja.
    puerto->OSPEEDR &= ~(3U << (2U * pin));

    // Deshabilitar resistencias Pull-Up y Pull-Down.
    puerto->PUPDR &= ~(3U << (2U * pin));
}


// Funcion para escribir un nivel logico en un GPIO.
void escribir_pin(GPIO_TypeDef *puerto,
                  uint32_t pin,
                  uint8_t estado)
{
    /*
     * Registro BSRR:
     *
     * Bits 0 a 15: colocar el pin en nivel alto.
     * Bits 16 a 31: colocar el pin en nivel bajo.
     */

    if (estado == 1)
    {
        puerto->BSRR = (1U << pin);
    }
    else
    {
        puerto->BSRR = (1U << (pin + 16U));
    }
}


/********************************************************
 * ETAPA 5: SENSOR INDUCTIVO
 ********************************************************/


void configurar_sensor(void)
{
    // Configurar PB4 como entrada digital.
    GPIOB->MODER &= ~(3U << (2U * SENSOR_PIN));

    // Deshabilitar las resistencias internas.
    GPIOB->PUPDR &= ~(3U << (2U * SENSOR_PIN));
}

// Leer el estado real del sensor.
uint8_t leer_sensor(void)
{
    return (GPIOB->IDR >> SENSOR_PIN) & 1U;
}


/********************************************************
 * ETAPA 6: CONTROL DEL BUZZER
 ********************************************************/

// Configurar el LED D4 de la shield.
void configurar_led(void)
{
    // Establecer inicialmente el LED apagado.
    escribir_pin(GPIOB, LED_PIN, 1);

    // Configurar PB6 como salida digital.
    configurar_salida(GPIOB, LED_PIN);
}

// Encender el LED.
void led_encender(void)
{
    escribir_pin(GPIOB, LED_PIN, 0);
}

// Apagar el LED.
void led_apagar(void)
{
    escribir_pin(GPIOB, LED_PIN, 1);
}

// Configurar el pin PB10 para el servomotor.
void configurar_pin_servo(void)
{
    // Limpiar los bits de modo de PB10.
    GPIOB->MODER &= ~(3U << (2U * SERVO_PIN));

    // Configurar PB10 en modo de funcion alternativa.
    GPIOB->MODER |= (2U << (2U * SERVO_PIN));

    // Configurar la salida como push-pull.
    GPIOB->OTYPER &= ~(1U << SERVO_PIN);

    // Deshabilitar las resistencias internas.
    GPIOB->PUPDR &= ~(3U << (2U * SERVO_PIN));

    // Seleccionar la funcion alternativa AF1.
    GPIOB->AFR[1] &= ~(15U << 8U);
    GPIOB->AFR[1] |= (1U << 8U);
}

// Configurar TIM2 para generar la señal PWM.
void configurar_pwm_servo(void)
{
    // Detener el temporizador durante la configuracion.
    TIM2->CR1 = 0;

    // Obtener la frecuencia del reloj APB1.
    uint32_t divisor = (RCC->CFGR >> 8U) & 7U;
    uint32_t reloj_tim2 = SystemCoreClock;

    if (divisor >= 4U)
    {
        reloj_tim2 >>= (divisor - 3U);
        reloj_tim2 *= 2U;
    }

    // Configurar el contador a 1 MHz.
    TIM2->PSC = (reloj_tim2 / 1000000U) - 1U;

    // Establecer un periodo de 20 ms.
    TIM2->ARR = SERVO_PERIODO - 1U;

    // Configurar el canal 3 en modo PWM 1.
    TIM2->CCMR2 &= ~(7U << 4U);
    TIM2->CCMR2 |= (6U << 4U);

    // Habilitar la precarga del canal 3.
    TIM2->CCMR2 |= TIM_CCMR2_OC3PE;

    // Establecer la posicion inicial del servo.
    TIM2->CCR3 = SERVO_DETENIDO ;

    // Habilitar la salida del canal 3.
    TIM2->CCER |= TIM_CCER_CC3E;

    // Actualizar los registros del temporizador.
    TIM2->EGR = TIM_EGR_UG;

    // Iniciar el temporizador TIM2.
    TIM2->CR1 |= TIM_CR1_CEN;
}

// Mover el servo a su posicion inicial.
// Detener el servomotor.
void servo_reposo(void)
{
    TIM2->CCR3 = SERVO_DETENIDO;
}

// Girar el servo cuando se detecta metal.
void servo_detectado(void)
{
    TIM2->CCR3 = SERVO_AVANCE;
}

// Girar el servo en sentido contrario.
void servo_retroceso(void)
{
    TIM2->CCR3 = SERVO_RETROCESO;
}

/********************************************************
 * ETAPA 7: CONFIGURACION DE LA PANTALLA LCD
 ********************************************************/

void configurar_lcd(void)
{
    // Inicializar las señales en nivel bajo.
    escribir_pin(GPIOA, LCD_RS, 0);
    escribir_pin(GPIOC, LCD_E, 0);

    escribir_pin(GPIOB, LCD_D4, 0);
    escribir_pin(GPIOB, LCD_D5, 0);
    escribir_pin(GPIOC, LCD_D6, 0);
    escribir_pin(GPIOC, LCD_D7, 0);

    // Configurar los seis GPIO como salidas.
    configurar_salida(GPIOA, LCD_RS);
    configurar_salida(GPIOC, LCD_E);

    configurar_salida(GPIOB, LCD_D4);
    configurar_salida(GPIOB, LCD_D5);
    configurar_salida(GPIOC, LCD_D6);
    configurar_salida(GPIOC, LCD_D7);
}


// Generar un pulso en el terminal Enable de la LCD.
void lcd_pulso_enable(void)
{
    /*
     * La señal E permite que la pantalla
     * capture los datos presentes en D4-D7.
     */

    escribir_pin(GPIOC, LCD_E, 0);
    delay_ms(1);

    escribir_pin(GPIOC, LCD_E, 1);
    delay_ms(1);

    escribir_pin(GPIOC, LCD_E, 0);
    delay_ms(1);
}


// Enviar cuatro bits a la pantalla.
void lcd_enviar_4bits(uint8_t dato)
{
    /*
     * Distribucion de los cuatro bits:
     *
     * Bit 0 -> D4
     * Bit 1 -> D5
     * Bit 2 -> D6
     * Bit 3 -> D7
     */

    escribir_pin(GPIOB, LCD_D4, (dato >> 0) & 1U);
    escribir_pin(GPIOB, LCD_D5, (dato >> 1) & 1U);
    escribir_pin(GPIOC, LCD_D6, (dato >> 2) & 1U);
    escribir_pin(GPIOC, LCD_D7, (dato >> 3) & 1U);

    lcd_pulso_enable();
}


// Enviar un byte completo a la LCD.
void lcd_enviar_byte(uint8_t dato, uint8_t rs)
{
    /*
     * RS = 0: enviar un comando.
     * RS = 1: enviar un caracter.
     */

    escribir_pin(GPIOA, LCD_RS, rs);

    /*
     * Como trabajamos en modo de 4 bits,
     * dividimos cada byte en dos partes.
     */

    // Enviar los cuatro bits mas significativos.
    lcd_enviar_4bits(dato >> 4);

    // Enviar los cuatro bits menos significativos.
    lcd_enviar_4bits(dato & 0x0F);

    delay_ms(1);
}


// Enviar comandos de control a la pantalla.
void lcd_comando(uint8_t comando)
{
    lcd_enviar_byte(comando, 0);

    // Limpiar pantalla requiere un tiempo adicional.
    if (comando == 0x01 || comando == 0x02)
    {
        delay_ms(2);
    }
}


// Enviar un caracter individual.
void lcd_caracter(char caracter)
{
    lcd_enviar_byte((uint8_t)caracter, 1);
}


// Mostrar una cadena completa de texto.
void lcd_texto(const char *texto)
{
    while (*texto != '\0')
    {
        lcd_caracter(*texto);

        texto++;
    }
}


// Posicionar el cursor en la pantalla.
void lcd_cursor(uint8_t fila, uint8_t columna)
{
    /*
     * Primera fila: direccion 0x80.
     * Segunda fila: direccion 0xC0.
     */

    if (fila == 0)
    {
        lcd_comando(0x80 + columna);
    }
    else
    {
        lcd_comando(0xC0 + columna);
    }
}


// Limpiar todos los caracteres.
void lcd_limpiar(void)
{
    lcd_comando(0x01);
}


// Inicializar la pantalla LCD1602A.
void lcd_inicializar(void)
{
    // Esperar la estabilizacion de la alimentacion.
    delay_ms(50);

    escribir_pin(GPIOA, LCD_RS, 0);

    // Secuencia inicial del controlador HD44780.
    lcd_enviar_4bits(0x03);
    delay_ms(5);

    lcd_enviar_4bits(0x03);
    delay_ms(5);

    lcd_enviar_4bits(0x03);
    delay_ms(1);

    // Seleccionar interfaz de cuatro bits.
    lcd_enviar_4bits(0x02);

    // Modo 4 bits, dos filas y caracteres 5x8.
    lcd_comando(0x28);

    // Apagar temporalmente la pantalla.
    lcd_comando(0x08);

    // Limpiar la pantalla.
    lcd_comando(0x01);

    // Incrementar automaticamente el cursor.
    lcd_comando(0x06);

    // Encender pantalla sin cursor visible.
    lcd_comando(0x0C);
}


/********************************************************
 * ETAPA 8: INTERRUPCIONES EXTERNAS EXTI Y NVIC
 ********************************************************/

void configurar_interrupcion_sensor(void)
{
    /*
     * EXTI4 corresponde al pin numero 4.
     * Mediante SYSCFG seleccionamos GPIOB
     * como origen de la interrupcion.
     */

    // Deshabilitar temporalmente EXTI4.
    EXTI->IMR1 &= ~(1U << 4);

    // Asociar PB4 con EXTI4.
    SYSCFG->EXTICR[1] &= ~(0xFU);
    SYSCFG->EXTICR[1] |= 0x1U;

    // Detectar flanco ascendente: 0 -> 1.
    EXTI->RTSR1 |= (1U << 4);

    // Detectar flanco descendente: 1 -> 0.
    EXTI->FTSR1 |= (1U << 4);

    // Limpiar interrupciones pendientes.
    EXTI->PR1 = (1U << 4);

    // Habilitar la linea EXTI4.
    EXTI->IMR1 |= (1U << 4);

    /*
     * NVIC administra las interrupciones
     * que recibe el procesador Cortex-M4.
     */

    NVIC_SetPriority(EXTI4_IRQn, 2);

    NVIC_EnableIRQ(EXTI4_IRQn);
}


// Rutina de servicio de interrupcion del sensor.
void EXTI4_IRQHandler(void)
{
    // Comprobar si EXTI4 genero la interrupcion.
    if (EXTI->PR1 & (1U << 4))
    {
        // Informar al programa principal del evento.
        evento_sensor = 1;

        // Limpiar la bandera de interrupcion.
        EXTI->PR1 = (1U << 4);
    }
}


/********************************************************
 * ETAPA 9: MENSAJES DE LA PANTALLA
 ********************************************************/

void mostrar_sin_metal(void)
{
    lcd_limpiar();

    lcd_cursor(0, 0);
    lcd_texto("SIN METAL");

    lcd_cursor(1, 0);
    lcd_texto("SISTEMA ACTIVO");
}


void mostrar_metal_detectado(void)
{
    lcd_limpiar();

    lcd_cursor(0, 0);
    lcd_texto("METAL DETECTADO");

    lcd_cursor(1, 0);
    lcd_texto("ALERTA ACTIVA");
}


/********************************************************
 * ETAPA 10: PROGRAMA PRINCIPAL
 ********************************************************/

int main(void)
{
    // Variables de estado del sensor.
    uint8_t estado_anterior = 0;
    uint8_t estado_actual = 0;
// Variable que indica si el servo esta girando.
    uint8_t servo_activo = 0;

// Instante en el que comienza el movimiento.
    uint32_t inicio_servo = 0;


    // ==========================================
    // INICIALIZACION DE TODOS LOS PERIFERICOS
    // ==========================================

    configurar_relojes();

    configurar_systick();

    configurar_sensor();

    configurar_led();

 // Configurar el servomotor.
    configurar_pin_servo();

    configurar_pwm_servo();

    servo_reposo();

    configurar_lcd();

    lcd_inicializar();

    configurar_interrupcion_sensor();

    led_apagar();


    // ==========================================
    // MENSAJE DE BIENVENIDA
    // ==========================================

    lcd_cursor(0, 0);
    lcd_texto("DETECTOR METAL");

    lcd_cursor(1, 0);
    lcd_texto("INICIANDO...");

    delay_ms(1500);

    mostrar_sin_metal();

    // Solicitar una primera lectura del sensor.
    evento_sensor = 1;


    // ==========================================
    // CICLO INFINITO DEL MICROCONTROLADOR
    // ==========================================

    while (1)
    {
        /*
         * Cuando el sensor genera una interrupcion,
         * el programa principal procesa el evento.
         */

        if (evento_sensor)
        {
            evento_sensor = 0;

            estado_actual = leer_sensor();

            // Comprobar si cambio el estado.
            if (estado_actual != estado_anterior)
            {
                if (estado_actual == 1)
                {
                    // Metal detectado.
                    led_encender();

                    servo_detectado();
                    inicio_servo = milisegundos;
                    servo_activo = 1;

                    mostrar_metal_detectado();
                }
                else
                {
                    // El objeto metalico fue retirado.
                    led_apagar();

                    servo_retroceso();

                    inicio_servo = milisegundos;
                    servo_activo = 1;   

                    mostrar_sin_metal();
                }

                // Actualizar el estado anterior.
                estado_anterior = estado_actual;
            }
        }
        // Detener el servo despues del tiempo establecido.
if (servo_activo)
{
    if ((uint32_t)(milisegundos - inicio_servo)
        >= SERVO_TIEMPO_GIRO)
    {
        servo_reposo();
        servo_activo = 0;
    }
}


       
    }
}
