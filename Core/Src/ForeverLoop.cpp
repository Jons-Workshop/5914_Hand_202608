/*
 * ForeverLoop.cpp
 *
 *  Created on: Aug 9, 2025
 * 	Author	-	Jon Freeman  B Eng Hons MIET
 *
 *	//	This is the Bluetooth Hand Controller with 320x480 Graphic Touch Screen
 *
 */
#include 	"main.h"
#include	<cstring>
#include	<cstdio>
#include	<cmath>
#include	<new>	//	//	needed to handle std::nothrow

#include	"ProjectLocoHC.hpp"
#include	"Serial.hpp"

extern	Serial	pc	;	//	Created in Utils.cpp
extern	Serial	bt	;

#define	CENTRE_ZERO_KNOB_MODE	false

//extern	UART_HandleTypeDef	huart1;	//	uarts used in this project
//extern	UART_HandleTypeDef	huart2;	//	uarts used in this project

//Serial				pc	{huart1, 500, 750}	;		//	which uart, tx buff size, rx buff size
//Serial				bt	{huart2, 410, 420}	;		//

//	This is the Bluetooth Hand Controller with 320x480 Graphic Touch Screen

LSClass	Loco_State 			= LSClass::Startup;		//	Power-on default
LSClass	Loco_Direction 		= LSClass::Park;			//	When driving is 'Forward' or 'Reverse'. Other states 'Drift' and 'Park'

//char	TodaysLogFileName[32];			//	Each time prog runs a new .csv file is created. This holds its name.
extern	char 	TodaysLogFileName[];	//	in sd_card.cpp
extern	int	set_odometer_rtc	()	;	//	Set odometer Date and Time only
extern	int	get_odometer_distance	(uint32_t & odo_reading)	;	//	Read most recent odometer uint32_t from file

extern	uint32_t	touch_time;
extern	uint32_t	forever_loop_timer;
extern	uint32_t	slow_loop_timer;
extern	bool		systick_second;
extern	bool		quarter_sec;
extern	bool		flag_20Hz;
extern	bool		ms10;
extern	bool		exti_flag;
extern	bool		Bluetooth_connected_pres;	//	In main.c
extern	bool		Bluetooth_connected_prev;	//	In main.c
extern	uint32_t	exti_cnt;
extern	float		V_Loco_Batt;
extern	float		V_HC_Batt;

extern	bool	ticked	()	;	//	Returns true if a SysTick has occurred since last call to ticked()
extern	void	motor_speed_bars	(float * norm_src)	;	//	normalised (0.0-1.0) values brought in array of floats
extern	void	check_commands	()	;	//	Called from ForeverLoop

extern	void	draw_driving_screen	(LSClass, bool CZ)	;	//	CZ true centre zero
extern	void	draw_setup_screen	()	;
extern	void	loco_run_screen_setup	()	;
extern	void	DrawMPH	(float speed)	;
extern	void	adjust_knob		(uint16_t X, uint16_t Y, bool touch)	;
extern	double	read_knob	()	;
extern	void	scan_buttons	(size_t X, size_t Y, bool touch)	;
extern	void	pippy	()	;		//	Draws advancing row of '.' while searching for bluetooth connection
extern	void	activate_fr_buttons	();
extern	void	update_run_screen	();
extern	bool	start_ADC	()	;	//	Inputs
extern	double	get_supply_voltage	()	;
extern	void	seeaddata	()	;
extern	bool	adc_updates	()	;	//	Call this often
extern	void	loco_batt_display_update	(float V)	;
extern	void	hh_batt_display_update	(float V)	;
//extern	uint32_t	get_rx_ping_cnt	()	;	//	{	return	(received_pings);	}	Where is this?
//extern	void		clr_rx_ping_cnt	()	;	//	{	received_pings = 0L;	}	Where is this?
//extern	void SD_Card_Test(void);
extern	char *	createfilename	(char * dest)	;


extern	"C"	{
	bool	touch_rx	(uint8_t * rxbuff, size_t len)	;
	bool	DrawPixel	(uint32_t X, uint32_t Y, uint16_t Colour)	;
	bool	set_spi_prsc	(uint16_t	val)	;	//	New June 2026 use 2, 4, 8, ... 256
}


bool	set_Loco_Direction	(LSClass	new_direction)	{
	switch	(new_direction)	{
	case	LSClass::Forward:
	case	LSClass::Reverse:
		Loco_Direction = new_direction;
		break;
	default:
		break;
	}
	return	(true);
}

#define	POWER_ON	(HAL_GPIO_WritePin(PWR_HOLD_GPIO_Port, PWR_HOLD_Pin, GPIO_PIN_SET))
#define	POWER_OFF	(HAL_GPIO_WritePin(PWR_HOLD_GPIO_Port, PWR_HOLD_Pin, GPIO_PIN_RESET))
/*
void	Loco_State_Machine	()	{	//	called twice per sec MOVE THIS INTO foreverloop
	if	(!(Bluetooth_connected_pres))
		Loco_State = LSClass::Setup_Menu;
	switch	(Loco_State)	{
	case	LSClass::Power_On:
//		draw_setup_screen	();
//		Bluetooth_connected = false;	//	probably is anyway
		Loco_State = LSClass::Connecting;
		break;
	case	LSClass::Connecting:
		//	bt.when returns time_ms_of_most_recent_rx, i,e, time of 'CR' in latest message received (see Serial.hpp)
		if	(bt.when() > (HAL_GetTick() - 500))	{	//	Have had verifiable comms over Bluetooth within the most recent half-second
			bt.write	("dr0\r\n", 5);			//	Command for brakes on, power off
			pc.write	("Trans from No_Connection to Setup_Menu\r\n", 40);
			activate_fr_buttons	();
//			Loco_State = LSClass::Setup_Menu;	//	stay here until driver does something like press a button
		}
		pippy	();	//	Draws advancing row of '.' while searching for bluetooth connection
		break;
	case	LSClass::Setup_Menu:	//	stay here until driver does something like press a button
		loco_batt_display_update	(V_Loco_Batt);
		if	((Loco_Direction == LSClass::Forward) || (Loco_Direction == LSClass::Reverse))	{
			Loco_State = Loco_Direction;	//	Forward or Reverse
			draw_driving_screen	(Loco_Direction, CENTRE_ZERO_KNOB_MODE);
		}
		break;
	case	LSClass::Forward:
	case	LSClass::Reverse:
		update_run_screen	();
		break;
	default:
		break;
	}
}
*/
//CircularBuffer<uint8_t>	newrxbuff	((size_t)100)	;

////uint8_t *	graph_buffer = new (std::nothrow) uint8_t[GRAFBUFFSIZE] { 0 };	//	Allocate and initialise buffer space if possible


//constexpr	char	const	version_str[] = "Info About Project Here," __DATE__;
constexpr	char	const	version_str[] = "5914 Bluetooth_Hand_Controller_202608, Jon Freeman B Eng (Hons) MIET, " __DATE__;
const 	char * 	get_version	()	{	//	Makes above available throughout code.
	return	(version_str);
}

class	my_ID_class	{	//	Read unique STM32 die ident	SAME as in EMC26 code
	const	uint16_t ID8 = (READ_REG(*((uint32_t *)(UID_BASE + 0))) +	//	checksum method appears more random-like
			READ_REG(*((uint32_t *)(UID_BASE + 0))) 			+
			((READ_REG(*((uint32_t *)(UID_BASE + 0)))) >> 8) 	+
			((READ_REG(*((uint32_t *)(UID_BASE + 0)))) >> 16) 	+
			((READ_REG(*((uint32_t *)(UID_BASE + 0)))) >> 24) 	+
			READ_REG(*((uint32_t *)(UID_BASE + 1))) 			+
			((READ_REG(*((uint32_t *)(UID_BASE + 1)))) >> 8) 	+
			((READ_REG(*((uint32_t *)(UID_BASE + 1)))) >> 16) 	+
			((READ_REG(*((uint32_t *)(UID_BASE + 1)))) >> 24) 	+
			((READ_REG(*((uint32_t *)(UID_BASE + 2)))) >> 8) 	+
			((READ_REG(*((uint32_t *)(UID_BASE + 2)))) >> 16) 	+
			READ_REG(*((uint32_t *)(UID_BASE + 2))) 			+
			((READ_REG(*((uint32_t *)(UID_BASE + 2)))) >> 24))  ;	//	8 bit sum of 12 bytes
public:

	uint16_t	get_ID8		()	const	{		return		(0x0ff & ID8);	}

}	My_ID	;




/**	class	touch_reader_class	{
 *
 */
class	touch_reader_class	{		//	Touch screen data through i2c, touch controller informs system using EXTI
	uint8_t		i2cbf	[16] { 0 };	//	need min 16, values to read from touch controller
public:
	touch_reader_class	()	{}	;	//	empty constructor
	bool	update_due_to_interrupt	()	//	Returns true if i2c functions return HAL_OK indicating good device read
	{
		return	(touch_rx	(i2cbf, 13))	;	//	Read regs 0x00 to 0x0e
	}	;

	uint16_t	P1X			()	{	return	(((i2cbf[0x03]  & 0x0f) << 8) | i2cbf[0x04]);	}	;
	uint16_t	P1Y			()	{	return	(((i2cbf[0x05]  & 0x0f) << 8) | i2cbf[0x06]);	}	;
	uint16_t	P2X			()	{	return	(((i2cbf[0x09]  & 0x0f) << 8) | i2cbf[0x0a]);	}	;
	uint16_t	P2Y			()	{	return	(((i2cbf[0x0b]	& 0x0f) << 8) | i2cbf[0x0c]);	}	;
//	uint16_t	P1Weight	()	{	return	(i2cbf[0x07]);	}	;	//	does not work as per spec
//	uint16_t	P1Area		()	{	return	(i2cbf[0x08] >> 4);	}	;	//	does not work as per spec
//	uint16_t	P2Weight	()	{	return	(i2cbf[0x0d]);	}	;	//	does not work as per spec
//	uint16_t	P2Area		()	{	return	(i2cbf[0x0e] >> 4);	}	;	//	does not work as per spec
}	touch	;




/*
const char * atptr[] = {
//const uint8_t * atptr[] = {
		"AT\r\n\0",
		"AT+reset\r\n\0",

		"AT+name=Controller_5914\r\n\0",
//		"AT+name=Loco_5914\r\n\0",
		"AT+role=1\r\n\0",				//	0 slave, 1 master
		"AT+cmode=0\r\n\0",				//	connect mode 0 fixed address, 1 any address
//		"AT+bind=1234, 56, abcdef\r\n\0",	//	address of remote to bind to
//		"AT+bind=98D3, 31, F710E7\r\n\0",	//	address of controller to bind to
		"AT+bind=98D3, 21, F83B02\r\n\0",	//	address of remote to bind to
		"AT+UART=115200, 0, 0\r\n",
		"AT+version?\r\n\0",
		"AT+addr?\r\n\0",
		"AT+name?\r\n\0",
		"AT+rname?\r\n\0",
		"AT+role?\r\n\0",
		"AT+class?\r\n\0",
		"AT+pswd?\r\n\0",
		"AT+uart?\r\n\0",
		"AT+cmode?\r\n\0",
		"AT+bind?\r\n\0",
		"AT+state?\r\n\0",
		nullptr
};
*/

/**
 *
 *	cmode 1 connect any address
 *
 *
 *
 */
/**Hand Controller Commands			->		Loco_Interface Response example

*	?vb		request battery volts	->		vb 23.4					//
*	?ib		request battery current	->		ib -19.7				//
*	?s		request speed			->		s07.3					//
*	?m		request motor speed		->		m 1234 4567 2468 1967	//	list of rpm for number of motors
*	fw		command forward	nn		->		fw						//	fw forward, optional nn 0.0 to 1.0
*	re		command reverse	nn		->		re						//	re reverse, optional nn 0.0 to 1.0
*	dr		command power motors nn	->		dr						//	dr drive, nn 0.0 to 1.0
*	rb		command regen brake	nn	->		rb						//	regen brake nn = degree
*	pk		command park	nn		->		pk						//	park
*	h		command horn nn			->		h						//	n=0 horns off, n=1 horn1 on, n=2  horn2 on
*	p		command 'ping'			->		p						//	acknowledges connection
*/

/*void	bt_send_knob	()	{	//	only do this when needs be
	char	t[32];
	size_t	len = sprintf	(t, "dr%.3f\r\n", (read_knob() / 4.0) + 0.5);
	bt.write	(t, len);
}*/

//	This is the Bluetooth Hand Controller with 320x480 Graphic Touch Screen
//#ifdef	PROPER_PCB
void	power_off	()	{
	HAL_GPIO_WritePin(PWR_HOLD_GPIO_Port, PWR_HOLD_Pin, GPIO_PIN_RESET);	//	power off
	__disable_irq();
	HAL_Delay	(10000);
}
//#endif

void	bril	(uint16_t b)	{	//	Useful range 99 - 990
	TIM1->CCR1 = b;
}


//float	calc_mph	()	{
//}


#define	BRIL_MIN	(TIM1->CCR1 = 99)
#define	BRIL_MAX	(TIM1->CCR1 = 990)
#define	BRIGHT_TIME_SECS	120

extern	void	draw_clock	()	;
extern	int	new_csv_file	()	;	//	Picks up global FileName
extern	int	make_new_log_file	(const char *)	;	//	Picks up global FileName
extern	int	transmit_file	(char * fname)	;
extern	void	get_file_n	(int n)	;

//	This is the Bluetooth Hand Controller with 320x480 Graphic Touch Screen and SD card

uint32_t	global_odometer	{ 0L }	;
bool		sd_card_good	{ false }	;



class	btconnectstuff	{
#define	BLUETOOTH_TIMEOUT_MS	2000	//	2 seconds silence to drop out
#define	BLUETOOTH_ALIVE		((bt.when() + BLUETOOTH_TIMEOUT_MS) > uwTick)	//	boolean expression

	bool	bt_active_pres		{ false }	;	//	present
	bool	bt_active_prev		{ false }	;	//	previous
	bool	event_bt_connect	{ false }	;
	bool	event_bt_dropped	{ false }	;
	bool	tmp;

	void	update	()	{
		bt_active_prev = bt_active_pres;	//	Update bluetooth connection status
		bt_active_pres = BLUETOOTH_ALIVE;	//	looks at time since most recent Rx

		if	(bt_active_pres & !bt_active_prev)	{	//	Edge detected - Newly active. Can unlock drive capabilities
			pc.write	("BT Active\r\n", 11);
			event_bt_connect = true ;
			event_bt_dropped = false ;
		}

		else if	(!bt_active_pres & bt_active_prev)	{	//	Edge detected - Newly inactive. Must lock drive capabilities
			pc.write	("BT InActive\r\n", 13);
			event_bt_connect = false ;
			event_bt_dropped = true ;
		}
	}

public:
	btconnectstuff	()	{}	;	//	constructor

	bool	active	()	{
		update	();
		return	(bt_active_pres);
	}

	bool	connect_event	()	{	//	if true, call resets flag
		update	();
		tmp = event_bt_connect;
		event_bt_connect = false;
		return	(tmp)	;
	}

	bool	disconnect_event	()	{	//	if true, call resets flag
		update	();
		tmp = event_bt_dropped;
		event_bt_dropped = false;
		return	(tmp)	;
	}

}	bt_status	;

extern	void	DrawMPH	(float speed)	;


extern "C" void	ForeverLoop	()	{	// Jumps to here from 'main.c'
	char	t[164];
	size_t	len;
	int		rv;
	uint32_t	qtrseccnt	{ 0L }	;
	uint32_t	seconds		{ 0L }	;
	uint32_t	dimtime_sec	{ BRIGHT_TIME_SECS }	;	//	two minutes
	uint32_t	tmp	;
	bool		bright_display	{ true }	;
	LSClass	state = LSClass::Startup;
//	bool	local_connected = false;

	POWER_ON;

	pc.start_rx();
	bt.start_rx();
	pc.write	("\r\n\n\n", 4);
	pc.write	(get_version(), strlen(get_version()));
	len = sprintf	(t, ", Chip ID 0x%2x\r\n", My_ID.get_ID8());
	pc.write	(t, len);

//	len = sprintf	(t, "pc Rx bufflen = %d\r\n", pc.rx_buffer_size());
//	pc.write	(t, len);
//	len = sprintf	(t, "pc Tx bufflen = %d\r\n", pc.tx_buffer_size());
//	pc.write	(t, len);
//	len = sprintf	(t, "bt Rx bufflen = %d\r\n", bt.rx_buffer_size());
//	pc.write	(t, len);
//	len = sprintf	(t, "bt Tx bufflen = %d\r\n", bt.tx_buffer_size());
//	pc.write	(t, len);

	start_ADC	();		//	Continuous ping pong buffering. Reads battery voltage
//	draw_setup_screen	()	;	//	assumes no bluetooth connection yet. State machine does this


	createfilename	(TodaysLogFileName);	//	get e.g. "20260804-124516" - file created date and time is the filename.csv
	pc.write	(TodaysLogFileName, strlen(TodaysLogFileName));
	pc.write	(" is the new log filename\r\n", 22);
	pc.tx_any_buffered();
	rv = make_new_log_file	(TodaysLogFileName);
	if	(rv == 0)	{			//	Believe SD card working
		sd_card_good = true;
		len = sprintf	(t, "Created log file [%s]\r\n", TodaysLogFileName);
		pc.write	(t, len);
		int odo = set_odometer_rtc	();			//	put date and time ",20260816,122436\n" in odometer file
		len = sprintf	(t, "set_odometer_rtc retd %d\r\n", odo);	//	returns FR_OK (0) or not
		pc.write	(t, len);
		odo	= get_odometer_distance	(global_odometer)	;	//	Read most recent odometer uint32_t from file
		len = sprintf	(t, "get_odometer_distance fn retd %d, distance [%ld]\r\n", odo, global_odometer);
		pc.write	(t, len);
	}
	else	{
		len = sprintf	(t, "make_new_log_file FAILED %d\r\n", rv);
		pc.write	(t, len);
	}

//	transmit_file	((char*)"Log.txt");


//	SD_Card_Test();

//	get_file_n	(47);


	HAL_GPIO_WritePin(TP_RST_GPIO_Port, TP_RST_Pin, GPIO_PIN_SET);	//	Release touch screen reset

	while	(true)	{	//	always. Head of forever loop.
		if	(systick_second)	{		//	Once per second
			systick_second = false;
			seconds++;
			draw_clock();	//	once per sec

			DrawMPH	(3.142);

			bt.write	("?log\r\n", 6);	//	ask for volts, Joules, RPM, amps, speed info

			if	(bright_display && (dimtime_sec < seconds))	{	//	energy saving display dim when not touched for n seconds
				bright_display = false;
				BRIL_MIN;
			}
			if	((seconds % 3) == 0)	{	//	every three secs stuff
				V_HC_Batt = get_supply_voltage();				//	Read voltage of local hand controller battery
				hh_batt_display_update	(V_HC_Batt);
				if	((tmp = pc.test_error(0xffffffff)) != 0)	{
					len = sprintf	(t, "pc errors %08lx\r\n", tmp);
					pc.write	(t, len);
					pc.clear_error(2);	//	This is 'overrun' that gets set when trying to write too much. No data written when attempting overrun
					pc.report_error();
				}
				if	((tmp = bt.test_error(0xffffffff)) != 0)	{
					len = sprintf	(t, "bt errors %08lx\r\n", tmp);
					pc.write	(t, len);
				}
			}

		}		//	Endof if (systick_second)

		if	(ticked())	{
			adc_updates	();		//	check this once per millisec

			if	(quarter_sec)	{	//	four times per sec or so, check connection not dropped
				quarter_sec = false;
				qtrseccnt++;
				if	(qtrseccnt > 3)	{	//	Once per second stuff
					qtrseccnt = 0L;
				}

				if	((qtrseccnt & 1) == 0)	{	//	half sec stuff
//					if	(local_connected)	{	//	if bluetooth IS connected
					if	(bt_status.active())	{	//	if bluetooth IS connected
						bt.write	("?vis\r\n", 6);	//	ask for volts, amps, speed info
					}
				}

				//	quarter second stuff
//				if	(local_connected)	{		//	quarter second stuff
					if	(bt_status.disconnect_event())	{	//	Might be better to leave all this sort of stuff to state machine
//					}
//					if	((bt.when() + 2500) < uwTick)	{	//	All gone quiet for 2500ms, suspect connection failed
//						clr_rx_ping_cnt	();
//						local_connected = false;
						draw_setup_screen	();			//	Connection not made, show Connecting Bluetooth Search  . . .
						len = sprintf	(t, "Bluetooth Connection Dropped\r\n");
						pc.write	(t, len);
						state = LSClass::BT_Dropped;
					}
//				}
			}		//	Endof if (quarter_sec)
					//	drop back into if (ticked())
			//			if	((uwTick % 50) == 2)	{	//	do at 20 Hz or thereabouts
			if	(flag_20Hz)	{	//	do at 20 Hz or thereabouts
				flag_20Hz = false;

				if	(exti_flag)	{				//	Got interrupt due to screen finger touch
					touch.update_due_to_interrupt();	//	returns bool
					BRIL_MAX;
					dimtime_sec = seconds + BRIGHT_TIME_SECS;
					bright_display = true;
					pc.write	("touch\r\n", 7);
				}
				adjust_knob		(touch.P1X(), touch.P1Y(), exti_flag)	;	//	update with latest touch positions if touched, auto move if not touched
				scan_buttons	(touch.P1X(), touch.P1Y(), exti_flag)	;
				exti_flag = false;
			}

			switch	(state)	{

//			case	LSClass::Power_On:	//	When unit first switched on
//				state = LSClass::Startup;
//				break;

			case	LSClass::BT_Dropped:
				len = sprintf	(t, "Bluetooth Dropped, next is Startup\r\n");
				pc.write	(t, len);
				Loco_Direction = LSClass::Park;
				state = LSClass::Startup;
				break;

			case	LSClass::Startup:
//				clr_rx_ping_cnt	();
//				local_connected = false;
				draw_setup_screen	();
				pc.write	("Starting Up\r\n", 13);
				state = LSClass::Start_Search;
				break;

			case	LSClass::Start_Search:
				len = sprintf	(t, "Searching for Bluetooth Connection\r\n");
				pc.write	(t, len);
				state = LSClass::Searching;
				break;

			case	LSClass::Searching:	//	trying to establish bluetooth connection
//				if	(get_rx_ping_cnt() > 3)	{	//	rx_ping_cnt gets incremented when "p\r" received over Bluetooth
				if	(bt_status.connect_event())	{	//	rx_ping_cnt gets incremented when "p\r" received over Bluetooth
					len = sprintf	(t, "Bluetooth Connection Established\r\n");
					pc.write	(t, len);
//					local_connected = true;
//					clr_rx_ping_cnt	();
					state = LSClass::BT_Connected;
				}
				else	{
					if	((uwTick % 50) == 0)
						bt.write	("p\r", 2);	//	Not connected, so issue speculative 'ping' every 50ms or so
				}
				break;

			case	LSClass::BT_Connected:
				activate_fr_buttons	();
				state = LSClass::In_Setup_Menu;
				break;

			case	LSClass::In_Setup_Menu:
				if	(Loco_Direction != LSClass::Park)	{
					state = LSClass::Run_Loco;
					draw_driving_screen(Loco_Direction, CENTRE_ZERO_KNOB_MODE);
				}
				break;

			case	LSClass::Run_Loco:
				if	(bt_status.disconnect_event())	{
					pc.write	("In Run_Loco, lost connection\r\n", 30);
					state = LSClass::Startup;
				}
				break;

			default:
				break;
			}


			check_commands	()	;

			pc.tx_any_buffered();
			bt.tx_any_buffered();

		}	//	Endof if (ticked())
	}		//	Endof while (true)
}

