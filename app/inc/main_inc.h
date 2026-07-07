/*
 * main.h
 *
 *  Created on: 1 mars 2022
 *      Author: anton
 */

#ifndef INC_MAIN_H_
#define INC_MAIN_H_

// FreeRTOS headers
#include "FreeRTOSConfig.h"
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "semphr.h"
#include "queue.h"
#include "event_groups.h"
#include "stream_buffer.h"
#include "factory_io.h"



//Actuator

#define distrib_c_ON 				1
#define distrib_c_msk				1
#define distrib_c_OFF				0


#define tapis_distrib_c_ON 			1<<1
#define tapis_distrib_c_msk			1<<1
#define tapis_distrib_c_OFF			0<<1


#define blocage_entree_pal_ON		1<<2
#define blocage_entree_pal_msk		1<<2
#define blocage_entree_pal_OFF		0<<2


#define ouverture_porte_ON 			1<<3
#define ouverture_porte_msk			1<<3
#define ouverture_porte_OFF			0<<3


#define poussoir_ON					1<<4
#define poussoir_msk				1<<4
#define poussoir_OFF				0<<4

#define clamp_ON					1<<5
#define clamp_msk					1<<5
#define clamp_OFF					0<<5


#define monter_ascenseur_ON 		1<<6
#define monter_ascenseur_msk		1<<6
#define monter_OFF					0<<6


#define descendre_ascenseur_ON 		1<<8
#define descendre_ascenseur_msk		1<<8
#define descendre_ascenseur_OFF		0<<8




#define ascenseur_to_limit_ON 		1<<9
#define ascenseur_to_limit_msk		1<<9
#define ascenseur_to_limit_OFF		0<<9



#define distrib_palette_ON				1<<10
#define distrib_palette_msk				1<<10
#define distrib_palette_OFF				0<<10


#define charger_palette_ON 			1<<11
#define charger_palette_msk			1<<11
#define charger_palette_OFF			0<<11


#define tapiscarton_vers_pal_ON 	1<<12
#define tapiscarton_vers_pal_msk	1<<12
#define tapiscarton_ves_pal_OFF		0<<12



#define tourner_c_ON 				1<<13
#define tourner_c_msk				1<<13
#define tourner_c_OFF				0<<13


#define decharger_palletiseur_ON 			1<<14
#define decharger_palletiseur_msk			1<<14
#define decharger_palletiseur_OFF			0<<14


#define charger_pal_ON				1<<16
#define charger_pal_msk				1<<16
#define charger_pal_OFF				0<<16

#define decharger_palette_ON 		1<<17
#define decharger_palette_msk		1<<17
#define decharger_palette_OFF		0<<17


#define tapis_pal_vers_asc_ON 		1<<18
#define tapis_pal_vers_asc_msk		1<<18
#define tapis_pal_vers_asc_OFF		0<<18


#define tapis_distrib_palette_ON 			1<<19
#define tapis_distrib_palette_msk			1<<19
#define tapis_distrib_palette_OFF			0<<19


#define tapis_fin_ON 				1<<20
#define tapis_fin_msk				1<<20
#define tapis_fin_OFF				0<<20


#define remover_ON					1<<21
#define remover_msk					1<<21
#define remover_OFF					0<<21


// Sensors

#define c_distribue         1 // ON init
#define c_envoye            1<<1 // ON init
#define entree_palettiseur  1<<2//ON init
#define porte_ouverte       1<<3
#define limite_poussoir     1<<4//ON init
#define clamped             1<<5
#define asc_RDC             1<<6//ON init
#define asc_1               1<<8
#define asc_2               1<<9
#define sortie_pal          1<<10
#define limite_porte        1<<11 //ON init
#define asc_mouvement       1<<12
#define entree_pal          1<<13
#define butee_c             1<<14

// Device header
#include "stm32f0xx.h"

// BSP functions
#include "bsp.h"

//typedef struct
//{
//	uint8_t sem_id; // Semaphore ID to use for publication
//	uint8_t sensor_id; // Awaited sensor ID
//	uint8_t sensor_state; // Awaited sensor State
//} subscribe_message_t;



// Global functions
int my_printf	(const char *format, ...);
int my_sprintf	(char *out, const char *format, ...);

typedef struct
{
	xSemaphoreHandle* psem; // Semaphore ID to use for publication
	uint8_t sensor_id; // Awaited sensor ID
	uint8_t sensor_state; // Awaited sensor State
} subscribe_message_t;

#endif /* INC_MAIN_H_ */
