#include <msp430fr6989.h> 
#include "GrLib/grlib/grlib.h"
#include "LcdDriver/lcd_driver.h"
void Initialize_ADC();
void Initialize_Buzzer(void);
void Buzzer_Set(unsigned char on);
void Setup_LCD(Graphics_Context *g_sContext);
void Draw_Circle(Graphics_Context *g_sContext, int location);
void Draw_Table(Graphics_Context *g_sContext);
void Draw_X(Graphics_Context *g_sContext, int location);
void Initialize_UART();
void uart_write_char(unsigned char ch);
unsigned char uart_read_char(void);
void uart_write_number(unsigned long n);
void uart_write_string(char *str);


#define FLAGS UCA1IFG // Contains the transmit & receive flags
#define RXFLAG UCRXIFG // Receive flag
#define TXFLAG UCTXIFG // Transmit flag
#define TXBUFFER UCA1TXBUF // Transmit buffer
#define RXBUFFER UCA1RXBUF // Receive buffer
int width = 127;
int height = 127;

/**
 * main.c
 */
int main(void)
{
	WDTCTL = WDTPW | WDTHOLD;	// stop watchdog timer
	
	//Initailize Variables
	int SPI_Locations[9] = {0,1,2,3,4,5,6,7,8};
	int i;
	// char ADC_Direction[4] = {'U','D','L','R'};
	P3SEL0 &= ~BIT2;            // Joystick pushbutton on P3.2
    P3SEL1 &= ~BIT2;
    P3DIR &= ~BIT2;
    P3REN |= BIT2;              // Pull up: pressed reads 0
    P3OUT |= BIT2;
	
	Graphics_Context g_sContext;
	PM5CTL0 &= ~LOCKLPM5;  // Enable GPIO pins
	
	//Initialize Functions
	Initialize_ADC();
	Initialize_Buzzer();
    Initialize_UART();

	Setup_LCD(&g_sContext);
	Draw_Table(&g_sContext);

	while(1)
	{
		unsigned int x, y;
        ADC12CTL0 |= ADC12SC;
        while (ADC12CTL1 & ADC12BUSY) { }
        x = ADC12MEM0;
        y = ADC12MEM1;
		
	} 
	return 0;
}



//Draws a X based on the location
//Adapts to the dimensions
void Draw_X(Graphics_Context *context, int location)
{
    int col = location % 3;
    int row = location / 3;
    int cx = width / 6 + col * (width / 3);
    int cy = height / 6 + row * (height / 3);
    int dx = width / 9;
    int dy = height / 9;

    Graphics_drawLine(context, cx-dx, cy-dy, cx+dx, cy+dy);
    Graphics_drawLine(context, cx+dx, cy-dy, cx-dx, cy+dy);
}

//Draws the intial 3x3 grid 
//Lines are 2 pixels wide
//Adapts to dimensions
void Draw_Table(Graphics_Context *g_sContext)
{
	//Vertical
	Graphics_drawLineV(g_sContext, width/3, 0, height);
	Graphics_drawLineV(g_sContext, 1 + width/3, 0, height);	

	Graphics_drawLineV(g_sContext, 2 * width/3, 0, height);
	Graphics_drawLineV(g_sContext, 1 + 2 * width/3, 0, height);	

	//Horizontal
	Graphics_drawLineH(g_sContext, 0, width, height/3);
	Graphics_drawLineH(g_sContext, 0, width, 1 + height/3);

	Graphics_drawLineH(g_sContext, 0, width, 2 * height/3);
	Graphics_drawLineH(g_sContext, 0, width, 1 + 2 * height/3);
}

//Draws circle based on the squares 0-8 
//Adapts to the width and height of LCD
//Can use width or height / 9
void Draw_Circle(Graphics_Context *g_sContext, int location)
{
	int x = width/6 + width/3 *((location + 1) % 3);
	int y = width/6 + width/3 * (location / 3);
	Graphics_drawCircle(g_sContext, x, y, width/9);
}

void Initialize_Buzzer(void)
{
    // BoosterPack buzzer is on J4.40 = P2.7/TB0.6.
    P2OUT &= ~BIT7;
    P2DIR |= BIT7;
    P2SEL1 &= ~BIT7;
    P2SEL0 &= ~BIT7;            // GPIO low while alarm is off

    TB0CCR0 = 999;             // 1 kHz tone with 1 MHz SMCLK
    TB0CCR6 = 500;             // Approximately 50% duty cycle
    TB0CCTL6 = OUTMOD_7;
    TB0CTL = TBSSEL__SMCLK | MC__UP | TBCLR;
}

void Initialize_ADC()
{
	// Configure the pins to analog functionality
	// X-axis: A10/P9.2, for A10 (P9DIR=x, P9SEL1=1, P9SEL0=1)
	P9DIR  &= ~BIT2;
	P9SEL1 |= BIT2;
	P9SEL0 |= BIT2;
	// BoosterPack vertical joystick: J3.26 -> P8.7/A4
	P8DIR  &= ~BIT7;
	P8SEL1 |= BIT7;
	P8SEL0 |= BIT7;
	// Turn off ENC (Enable Conversion) bit while modifying the configuration
	ADC12CTL0 &= ~ADC12ENC;
	//*************** ADC12CTL0 ***************
	// Set ADC12SHT0 (select the number of cycles that you computed)
	ADC12CTL0 = ADC12SHT0_3 | ADC12ON | ADC12MSC;
	//*************** ADC12CTL1 ***************
	// Set ADC12SHS (select ADC12SC bit as the trigger)
	// Set ADC12SHP bit
	// Set ADC12DIV (select the divider you determined)
	// Set ADC12SSEL (select MODOSC)
	ADC12CTL1 = ADC12SHS_0 | ADC12SHP | ADC12DIV_0 | ADC12SSEL_0 | ADC12CONSEQ_1;
	//*************** ADC12CTL2 ***************
	// Set ADC12RES (select 12-bit resolution)
	// Set ADC12DF (select unsigned binary format)
	ADC12CTL2 = ADC12RES_2;
	//*************** ADC12CTL3 ***************
	// Start the sequence at ADC12MEM0
    ADC12CTL3 = ADC12CSTARTADD_0;
	//*************** ADC12MCTL0 ***************
	// Set ADC12VRSEL (select VR+=AVCC, VR-=AVSS)
	// Set ADC12INCH (select channel A10)
	// Turn on ENC (Enable Conversion) bit at the end of the configuration
	ADC12MCTL0 = ADC12VRSEL_0 | ADC12INCH_10;
    ADC12MCTL1 = ADC12VRSEL_0 | ADC12INCH_4 | ADC12EOS;
	ADC12CTL0 |= ADC12ENC;
	return;
}

void Buzzer_Set(unsigned char on)
{
    if (on)
        P2SEL0 |= BIT7;        // Route TB0.6 PWM to the buzzer
    else
        P2SEL0 &= ~BIT7;       // GPIO low silences the buzzer
}

void Setup_LCD(Graphics_Context *g_sContext)
{
	//Crystal
	Crystalfontz128x128_Init(); 
	Crystalfontz128x128_SetOrientation(0);
	//Drivers
	Graphics_initContext(g_sContext, &g_sCrystalfontz128x128);
	Graphics_setBackgroundColor(g_sContext, GRAPHICS_COLOR_BLACK);
	Graphics_setForegroundColor(g_sContext, GRAPHICS_COLOR_WHITE);
	Graphics_clearDisplay(g_sContext);
}


void Initialize_UART()
{
    // Configure pins to UART functionality
    P3SEL1 &= ~(BIT4|BIT5);
    P3SEL0 |= (BIT4|BIT5);
    PM5CTL0 &= ~LOCKLPM5;
    // Main configuration register
    UCA1CTLW0 = UCSWRST;
    UCA1CTLW0 |= UCSSEL_2; // Set clock to SMCLK
    // Configure the clock dividers and modulators (and enable oversampling)
    UCA1BRW = 6; // divider
    // Modulators: UCBRF = 8 = 1000 --> UCBRF3 (bit #3)
    // UCBRS = 0x20 = 0010 0000 = UCBRS5 (bit #5)
    UCA1MCTLW = UCBRF3 | UCBRS5 | UCOS16;
    // Exit the reset state
    UCA1CTLW0 &= ~UCSWRST;
}

void uart_write_char(unsigned char ch)
{
    while((FLAGS & TXFLAG) == 0){}
    TXBUFFER = ch;
    return;
}

unsigned char uart_read_char(void)
{
    unsigned char temp;
    if((FLAGS & RXFLAG) == 0)
    {
        return 0;
    }
    temp = RXBUFFER;
    return temp;
}

void uart_write_number(unsigned long n)
{
    char digits[100];
    int count = 0;
    do{
        digits[count++] = (n % 10) + '0';
        n = n / 10;
    }while(n != 0);
    while (count > 0)
    {
        uart_write_char(digits[--count]);
    }
}

void uart_write_string(char *str)
{
    while(*str != '\0')
    {
        uart_write_char(*str++);
    }
}

