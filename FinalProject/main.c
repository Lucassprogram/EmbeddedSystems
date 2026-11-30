#include <msp430fr6989.h> 
#include "GrLib/grlib/grlib.h"
#include "LcdDriver/lcd_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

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
void Draw_Box(Graphics_Context *context, int location);
void Clear_Box(Graphics_Context *contet, int location);
int Move_Box(int x, int y, int location, Graphics_Context *g_sContext);
void Draw_Winning_Line(Graphics_Context *context, int Win_Index);
void Clear_X(Graphics_Context *context, int location);
void Clear_Circle(Graphics_Context *g_sContext, int location);


#define FLAGS UCA1IFG // Contains the transmit & receive flags
#define RXFLAG UCRXIFG // Receive flag
#define TXFLAG UCTXIFG // Transmit flag
#define TXBUFFER UCA1TXBUF // Transmit buffer
#define RXBUFFER UCA1RXBUF // Receive buffer
#define GAME_COUNT 2
int width = 127;
int height = 127;
int const GAME_STATE_COUNT = 3;
int const PLAYER_COUNT = 2;
int const Winning_Tiles[8][3] =
	{
		{0, 1, 2},
		{0, 3, 6},
		{0, 4, 8},
		{1 ,4, 7},
		{2, 5, 8},
		{2, 4, 6},
		{3, 4, 5},
		{6, 7, 8}
	};
enum Game_Status
{
	Unstarted,
	Started,
	Ended
};
enum Player_State
{
	P1,
	P2
};
typedef struct Game_State
{
	enum Game_Status status;
	enum Player_State player;
	int P1_Tiles[9];
	int P2_Tiles[9];
	int turn;
	int PvP;
	int winning_index;
}Game_State;

void Check_Game(Game_State games[], int game_no, Graphics_Context *context);//Needed to be moved down
int Bot_Move(const Game_State *game);
void Select_Gamemode(Game_State *game);
void Repopulate_Board(Game_State *game, Graphics_Context *context);

/**
 * main.c
 */
int main(void)
{
	WDTCTL = WDTPW | WDTHOLD;	// stop watchdog timer
	
	//Initailize Variables
	srand(time(NULL));
	int location = 0;
	P3SEL0 &= ~BIT2;            // Joystick pushbutton on P3.2
    P3SEL1 &= ~BIT2;
    P3DIR &= ~BIT2;
    P3REN |= BIT2;              // Pull up: pressed reads 0
    P3OUT |= BIT2;
	P3SEL0 &= ~(BIT0 | BIT1);  // GPIO
	P3SEL1 &= ~(BIT0 | BIT1);
	P3DIR  &= ~(BIT0 | BIT1);  // Inputs
	P3REN  |=  (BIT0 | BIT1);  // Pull-ups
	P3OUT  |=  (BIT0 | BIT1);
	unsigned char was_pressed = 0;
	unsigned char switch_was_pressed = 0;
	int unsigned active_game = 0;
	Game_State games[GAME_COUNT] = 
	{
		{Unstarted, P1, {-1, -1, -1, -1, -1, -1, -1, -1, -1}, {-1, -1, -1, -1, -1, -1, -1, -1, -1}, 0, 1, -1},
		{Unstarted, P1, {-1, -1, -1, -1, -1, -1, -1, -1, -1}, {-1, -1, -1, -1, -1, -1, -1, -1, -1}, 0, 1, -1}
	};

	Graphics_Context g_sContext;
	PM5CTL0 &= ~LOCKLPM5;  // Enable GPIO pins
	
	//Initialize Functions
	Initialize_ADC();
	Initialize_Buzzer();
    Initialize_UART();

	Setup_LCD(&g_sContext);
	Draw_Table(&g_sContext);

	Draw_Box(&g_sContext, 0);//Initial highlighted box

	while(1)
	{
		unsigned int x, y;
		//Highlight location box
		Draw_Box(&g_sContext, location);
		if (games[active_game].status == Unstarted) 
		{
			uart_write_string("Select gamemode for game #");
			uart_write_number(active_game + 1);
			uart_write_string("\r\n");
			Select_Gamemode(&games[active_game]);
			games[active_game].status = Started;
		}
        ADC12CTL0 |= ADC12SC;
        while (ADC12CTL1 & ADC12BUSY) { }
        x = ADC12MEM0;
        y = ADC12MEM1;
		unsigned char switch_pressed = ((P3IN & BIT1) == 0);
    	unsigned char pressed = ((P3IN & BIT2) == 0);
		if (switch_pressed && !switch_was_pressed) 
		{
			active_game = (active_game + 1) % GAME_COUNT;
			location = 0;
			Repopulate_Board(&games[active_game], &g_sContext);
		}
		if(games[active_game].status != Ended)
		{
		if((games[active_game].PvP == 0) && (games[active_game].turn % 2 == 1) && (games[active_game].turn < 9))//If in PvE
		{
			Clear_Box(&g_sContext, location);
			location = Bot_Move(&games[active_game]);
			Draw_X(&g_sContext, location);
			games[active_game].P2_Tiles[location] = 1;
			games[active_game].turn++;
			games[active_game].player = P1;//Switch player
		}
		else if((games[active_game].P1_Tiles[location] == -1) && 
			(games[active_game].P2_Tiles[location] == -1)) //Logic check if tile isn't taken
		{	
			if(pressed && !was_pressed)
			{
				if(games[active_game].player == P1)
				{
					Draw_Circle(&g_sContext, location);
					games[active_game].P1_Tiles[location] = 1;//Mark tile as taken
					games[active_game].player = P2;//Switch player
				}
				else
				{
					Draw_X(&g_sContext, location);
					games[active_game].P2_Tiles[location] = 1;//Mark tile as taken
					games[active_game].player = P1;//Switch player
				}
				games[active_game].turn++;
			}
		}
		Check_Game(games, active_game, &g_sContext);
		if(games[active_game].status == Started)
		{
			location = Move_Box(x, y, location, &g_sContext);
		}
		}
		was_pressed = pressed;
		switch_was_pressed = switch_pressed;
		__delay_cycles(200000);//Slow down inputs
	} 
	return 0;
}

//Clears X's and O's
//Repopulates
void Repopulate_Board(Game_State *game, Graphics_Context *context)
{
    int i;

    Graphics_clearDisplay(context);
    Draw_Table(context);

    for (i = 0; i < 9; i++) {
        if (game->P1_Tiles[i] == 1) Draw_Circle(context, i);
        if (game->P2_Tiles[i] == 1) Draw_X(context, i);
    }
	if (game->winning_index >= 0) {
		Draw_Winning_Line(context, game->winning_index);
	}
    Draw_Box(context, 0);  // If you reset selection to square 0
}

//Selects game modes
void Select_Gamemode(Game_State *game)
{
	uart_write_string("Select the top button for PvE and the bottom for PvP\r\n");

    while (1) {
        if ((P3IN & BIT1) == 0) {       // J4.32
            game->PvP = 1;
            while ((P3IN & BIT1) == 0) { }  // Wait for release
			uart_write_string("PvP selected\r\n");
            return;
        }
        if ((P3IN & BIT0) == 0) {       // J4.33
            game->PvP = 0;
            while ((P3IN & BIT0) == 0) { }
			uart_write_string("PvE selected\r\n");
            return;
        }
    }
}

//Picks random move based on game's state
int Bot_Move(const Game_State *game)
{
    int random_num;

    if (game->turn >= 9) return -1;  // Board full

    do {
        random_num = rand() % 9;
    } while (game->P1_Tiles[random_num] != -1 ||
             game->P2_Tiles[random_num] != -1);

    return random_num;
}

void Draw_Winning_Line(Graphics_Context *context, int Win_Index)
{
	int first = Winning_Tiles[Win_Index][0];
	int last = Winning_Tiles[Win_Index][2];

    int x1 = ((first % 3) * 2 + 1) * 128 / 6;
    int y1 = ((first / 3) * 2 + 1) * 128 / 6;
    int x2 = ((last  % 3) * 2 + 1) * 128 / 6;
    int y2 = ((last  / 3) * 2 + 1) * 128 / 6;

    Graphics_setForegroundColor(context, GRAPHICS_COLOR_GREEN);
    Graphics_drawLine(context, x1, y1, x2, y2);
    Graphics_setForegroundColor(context, GRAPHICS_COLOR_WHITE);
}

//Checks all winning patterns to current state
void Check_Game(Game_State games[], int game_no, Graphics_Context *context)
{
	//Check tiles owned by each player
	int i;
	for(i = 0; i < 8; i++)
	{
		if((games[game_no].P1_Tiles[Winning_Tiles[i][0]] == 1) && (games[game_no].P1_Tiles[Winning_Tiles[i][1]] == 1) && (games[game_no].P1_Tiles[Winning_Tiles[i][2]] == 1))
		{
			games[game_no].status = Ended;
			Draw_Winning_Line(context, i);
			games[game_no].winning_index = i;
			Buzzer_Set(1);
			__delay_cycles(1000000);
			Buzzer_Set(0);
			return;
		}
		if((games[game_no].P2_Tiles[Winning_Tiles[i][0]] == 1) && (games[game_no].P2_Tiles[Winning_Tiles[i][1]] == 1) && (games[game_no].P2_Tiles[Winning_Tiles[i][2]] == 1))
		{
			games[game_no].status = Ended;
			Draw_Winning_Line(context, i);
			games[game_no].winning_index = i;
			Buzzer_Set(1);
			__delay_cycles(1000000);
			Buzzer_Set(0);
			return;
		}
	}
}

//Moves selected box based off x and y
//Returns new location
int Move_Box(int x, int y, int location, Graphics_Context *g_sContext)
{
	//X default = about 2000, far left = 0, far right = 4000
	//Y default = about 2200, top = 4000, bottom = 0
	if(x < 1000 && (location % 3) != 0)//Makes sure it isn't left side
	{
		//Move box to the left
		Clear_Box(g_sContext, location--);
		Draw_Box(g_sContext, location);
	}
	else if(x > 3000 && !(location == 2 || location == 5 || location == 8))//Checks if on right side
	{
		//Move box to the right
		Clear_Box(g_sContext, location++);
		Draw_Box(g_sContext, location);
	}
	else if(y < 1000 && (location + 3 <= 8))//Checks by seeing if adding 3 is still in bounds
	{
		//Move box down
		Clear_Box(g_sContext, location);
		location += 3;
		Draw_Box(g_sContext, location);
	}
	else if(y > 3000 && (location - 3 >= 0))//Checks to see if it is in bounds
	{
		//Move box up
		Clear_Box(g_sContext, location);
		location -= 3;
		Draw_Box(g_sContext, location);
	}
	return location;
}

//Clears Box off location
//Adapts to dimensions
void Clear_Box(Graphics_Context *context, int location)
{
	int col = location % 3;
	int row = location / 3;

	int left   = col * 128 / 3 + 4;
	int right  = (col + 1) * 128 / 3 - 4;
	int top    = row * 128 / 3 + 4;
	int bottom = (row + 1) * 128 / 3 - 4;

	Graphics_Rectangle box = {left, top, right, bottom};
	Graphics_setForegroundColor(context, GRAPHICS_COLOR_BLACK);
	Graphics_drawRectangle(context, &box);
	Graphics_setForegroundColor(context, GRAPHICS_COLOR_WHITE);
}


//Draws the box based on location
//Adapts to dimensions
void Draw_Box(Graphics_Context *context, int location)
{
	int col = location % 3;
	int row = location / 3;

	int left   = col * 128 / 3 + 4;
	int right  = (col + 1) * 128 / 3 - 4;
	int top    = row * 128 / 3 + 4;
	int bottom = (row + 1) * 128 / 3 - 4;

	Graphics_Rectangle box = {left, top, right, bottom};
	Graphics_setForegroundColor(context, GRAPHICS_COLOR_PURPLE);
	Graphics_drawRectangle(context, &box);
	Graphics_setForegroundColor(context, GRAPHICS_COLOR_WHITE);
}

//Draws a X based on the location
//Adapts to the dimensions
void Draw_X(Graphics_Context *context, int location)
{
	int col = location % 3;
	int row = location / 3;

	int left   = col * 128 / 3;
	int right  = (col + 1) * 128 / 3 - 1;
	int top    = row * 128 / 3;
	int bottom = (row + 1) * 128 / 3 - 1;

	int cx = (left + right) / 2;
	int cy = (top + bottom) / 2;
	int size = 10; 

	Graphics_drawLine(context, cx-size, cy-size, cx+size, cy+size);
	Graphics_drawLine(context, cx+size, cy-size, cx-size, cy+size);
}

//Draws a X based on the location
//Adapts to the dimensions
void Clear_X(Graphics_Context *context, int location)
{
	int col = location % 3;
	int row = location / 3;

	int left   = col * 128 / 3;
	int right  = (col + 1) * 128 / 3 - 1;
	int top    = row * 128 / 3;
	int bottom = (row + 1) * 128 / 3 - 1;

	int cx = (left + right) / 2;
	int cy = (top + bottom) / 2;
	int size = 10; 

	Graphics_setForegroundColor(context, GRAPHICS_COLOR_BLACK);
	Graphics_drawLine(context, cx-size, cy-size, cx+size, cy+size);
	Graphics_drawLine(context, cx+size, cy-size, cx-size, cy+size);	
	Graphics_setForegroundColor(context, GRAPHICS_COLOR_WHITE);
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
	int size = 10;  
	int x = width/6 + width/3 *(location  % 3);
	int y = width/6 + width/3 * (location / 3);
	Graphics_drawCircle(g_sContext, x, y, size);
}

//Draws circle based on the squares 0-8 
//Adapts to the width and height of LCD
//Can use width or height / 9
void Clear_Circle(Graphics_Context *g_sContext, int location)
{
	int size = 10;  
	int x = width/6 + width/3 *(location  % 3);
	int y = width/6 + width/3 * (location / 3);
	Graphics_setForegroundColor(g_sContext, GRAPHICS_COLOR_BLACK);
	Graphics_drawCircle(g_sContext, x, y, size);
	Graphics_setForegroundColor(g_sContext, GRAPHICS_COLOR_WHITE);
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

