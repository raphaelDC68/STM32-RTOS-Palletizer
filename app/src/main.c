/*
 * main.c
 *
 *  Created on: 1 mars 2022
 *      Author: anton
 */


#include "main.h"
#define TAB_SUSCRIBE_SIZE 3
#define SENSOR_TABLE_SIZE 32

// Static functions
static void SystemClock_Config	(void);

// FreeRTOS tasks
void vTask1 		(void *pvParameters); 
void vTask2 		(void *pvParameters);
void vTask3			(void *pvParameters);
void Task_Pub 		(void *pvParameters);
void vTaskWrite 	(void *pvParameters);

// Kernel objects
xSemaphoreHandle xSem1; //Semaphore communiquant entre la tâche read et la tâche vTask1
xSemaphoreHandle xSem2; //Semaphore communiquant entre la tâche read et la tâche vTask2
xSemaphoreHandle xSem3; //Semaphore communiquant entre la tâche read et la tâche vTask3

xSemaphoreHandle xSem_butee_carton; //Semaphore synchro entre la tâche 1 et 2 si l'acceès à la butée carton est libre
xSemaphoreHandle xSem_arrive_carton; //Semaphore synchro entre la tâche 1 et 2 concernant l'arrivée de 2 cartons au niveau de la butée carton
xSemaphoreHandle xSem_etage1; //Semaphore synchro entre la tâche 2 et 3 concernant le poussage de 3 paires de cartons sur  la porte afin de l'ouvrir
xSemaphoreHandle xSem_etage2; //Semaphore synchro entre la tâche 3 et 2 concernant la bonne fermeture de la porte afin de renvoyer des cartons

xSemaphoreHandle xSem_DMA_TC; //Semaphore permettant de commmuniquer avec le DMA depuis la tâche write

xSemaphoreHandle xConsoleMutex; //Semaphore protegeant la communication avec le DMA dans la tâche write

xQueueHandle xSubscribeQueue; //Semaphore pour le message queue dans task pub afin de lire l'état des capteurs
xQueueHandle xConsoleQueue; //Semaphore dans task write afin d'activer/desactiver les actionneurs



// Define the message_t
subscribe_message_t message; 
typedef uint8_t command_message_t[60];
uint8_t	  tx_dma_buffer[FRAME_LENGTH];
uint8_t	  rx_dma_buffer[FRAME_LENGTH];

// Main program
int main()
{
	// Configure System Clock
	SystemClock_Config();

	// Initialize LED pin
	BSP_LED_Init();

	//Init push button
	BSP_PB_Init();

	// Initialize Debug Console
	BSP_Console_Init();

	// Start Trace Recording
//	vTraceEnable(TRC_START);

	// Create Semaphore object
	xSem1 = xSemaphoreCreateBinary();
	xSem2 = xSemaphoreCreateBinary();
	xSem3 = xSemaphoreCreateBinary();
	xSem_DMA_TC = xSemaphoreCreateBinary();


	xSem_arrive_carton =  xSemaphoreCreateBinary();
	xSem_butee_carton = xSemaphoreCreateBinary();


	xSem_etage1 = xSemaphoreCreateBinary();
	xSem_etage2 = xSemaphoreCreateBinary();

	xConsoleMutex = xSemaphoreCreateMutex();

	// Give a nice name to the Semaphore in the trace recorder
	vTraceSetSemaphoreName(xSem1, "xSEM1");
	vTraceSetSemaphoreName(xSem2, "xSEM2");
	vTraceSetSemaphoreName(xSem3, "xSEM3");
	vTraceSetSemaphoreName(xSem_arrive_carton, "xSem_arrive_carton");
	vTraceSetSemaphoreName(xSem_butee_carton, "xSem_butee_carton");
	vTraceSetSemaphoreName(xSem_etage1, "xSem_etage1");
	vTraceSetSemaphoreName(xSem_etage2, "xSem_etage2");

	vTraceSetSemaphoreName(xSem_DMA_TC, "xSem_DMA_TC");
	vTraceSetMutexName(xConsoleMutex, "Console Mutex");


	// Create Queue to hold console messages
	xSubscribeQueue = xQueueCreate(10, sizeof(subscribe_message_t *));
	xConsoleQueue = xQueueCreate(10, sizeof(command_message_t *));

	// Give a nice name to the Queue in the trace recorder
	vTraceSetQueueName(xSubscribeQueue, "Console Queue");

	// Create Tasks
	xTaskCreate(vTask1, 	"Task_1",	128, NULL, 1, NULL); //On met les différentes tâches(1,2 et 3) au même ordre de priorité
	xTaskCreate(vTask2, 	"Task_2",	128, NULL, 1, NULL); //Car on juge qu'il n'y a pas de tâche devant se réaliser avant les autres
	xTaskCreate(vTask3, 	"Task_3",	128, NULL, 1, NULL); //on alloue 128 en mémoire afin d'optimiser l'occupation du cpu par les tâches


	xTaskCreate(Task_Pub, 	"Task_Pub",	128, NULL, 2, NULL); //la tâche lisant les capteurs doit pouvoir se réaliser avec un ordre plus élevé que les 3 tâches
	xTaskCreate(vTaskWrite, "Task_Write",	128, NULL, 3, NULL);//la tâche activant des actionneurs est la plus importantes donc elle doit avoir un ordre plus important




	while(BSP_PB_GetState()==0);  //Pour lancer les tâches on doit appuyer sur le bouton bleu de la stm32




	// Start the Scheduler
	vTaskStartScheduler();

	while(1)
	{
		// The program should never be here...
	}
}

/*
 *	Task_1 
 * 
 * dans cette tâche on envoi des cartons jusqu'àu blocage de l'entrée palettiseur
 */
void vTask1 (void *pvParameters)
{
	//definition des infos pour la tache read
	subscribe_message_t message;
	subscribe_message_t *pm;

	//definition des infos pour la tache write
	command_message_t commandMessage;
	command_message_t *cm;
	uint32_t acmd= 0x00000000 ;
	uint32_t amsk= 0x00000000 ;



	//Initialisation des différents actionneurs nécessaires au bon fonctionnement de la tâche 1
    // i.e le tapis distribuant les cartons vers le blocage palletiseur et le tapis en dessous de la distribution de cartons
	amsk=tapis_distrib_c_msk | tapiscarton_vers_pal_msk;
	acmd= tapiscarton_vers_pal_ON | tapis_distrib_c_ON;
	FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
	cm = &commandMessage;
	//envoi du msg
	xQueueSendToBack(xConsoleQueue, &cm, 0);

	while(1)
	{
		//premier envoi de cartons
		amsk=distrib_c_msk;
		acmd=distrib_c_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);


		//on attend que le capteur de l'envoi carton passe à 0 (i.e qu'un carton passe devant)
		message.psem = &xSem1;
		message.sensor_id=1;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 0);
		// wait sem capteur
		xSemaphoreTake(xSem1,portMAX_DELAY);


		//on attend que ce capteur passe à 1(i.e que le carton ne soit plus devant le capteur)
		message.psem = &xSem1;
		message.sensor_id=1;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 0);
		// wait sem capteur
		xSemaphoreTake(xSem1,portMAX_DELAY);


		//on attend que le deuxieme carton coupe le capteur laser
		message.psem = &xSem1;
		message.sensor_id=1;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 0);
		// wait sem capteur
		xSemaphoreTake(xSem1,portMAX_DELAY);


		//Comme les deux cartons sont envoyé on arrête d'en envoyer
		amsk=distrib_c_msk ;
		acmd= distrib_c_OFF;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);


		//on regarde maintenant le capteur devant l'entrée pal (i.e quand il passe à 0 donc qu'un carton est actuellement à ce niveau)
		message.psem = &xSem1;
		message.sensor_id=2;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 0);
		// wait sem capteur
		xSemaphoreTake(xSem1,portMAX_DELAY);


		//on attend que ce carton ne soit plus devant le laser
		message.psem = &xSem1;
		message.sensor_id=2;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 0);
		// wait sem capteur
		xSemaphoreTake(xSem1,portMAX_DELAY);

		//on attend un deuxieme carton devant ce laser tel que décrit dans le reseau de pétri
		message.psem = &xSem1;
		message.sensor_id=2;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 0);
		// wait sem capteur
		xSemaphoreTake(xSem1,portMAX_DELAY);

		//on envoi le semaphore à la tache 2 (synchro entre la tâche 1 et 2) 
		//pour savoir si butee carton est libre car on a bien 2 cartons au niveau de blocage entree palettiseur
		xSemaphoreGive(xSem_arrive_carton);

		//on attend la synchro entre la tâche 2 et 1 pour savoir si la butée carton est libre avant de renvoyer des cartons
		xSemaphoreTake(xSem_butee_carton,portMAX_DELAY);
	}
}

/*
 *	Task_2
 *
 * Dans cette tâche on gère le blocage/déblocage de l'entrée vers le palettiseur jusqu'au poussage sur la porte et le clampage des cartons
 */

void vTask2 (void *pvParameters)
{
	//definition des infos pour la tache read
	subscribe_message_t message;
	subscribe_message_t *pm;
	//definition des infos pour la tache write
	command_message_t commandMessage;
	command_message_t *cm;
	uint32_t acmd= 0x00000000 ;
	uint32_t amsk= 0x00000000 ;


	//Initialisation des différents actionneurs nécessaires au bon fonctionnement de la tâche 2
	amsk= charger_pal_msk;
	acmd=  charger_pal_ON;
	FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
	cm = &commandMessage;
	//envoi du msg
	xQueueSendToBack(xConsoleQueue, &cm, 0);

	//initialisation d'un compteur nous permettant de savoir si l'on a bien poussé 3 fois des paires de cartons
	//sur la porte  afin d'ouvrir cette derniere
	int c=0;

	// on ouvre la barriere au tout début puis on la referme dans la boucle while
	amsk = blocage_entree_pal_msk;
	acmd = blocage_entree_pal_ON;
	FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
	cm = &commandMessage;
	//envoi du msg
	xQueueSendToBack(xConsoleQueue, &cm, 0);

	while(1)
	{
		// on attend que deux cartons soient arrivés au niveau de blocage du palettiseur
		//(reception de la synchro depuis la tâche 1)
		xSemaphoreTake(xSem_arrive_carton,portMAX_DELAY);

		// ouverture de la barriere
		amsk = blocage_entree_pal_msk;
		acmd = blocage_entree_pal_OFF;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//on verifie qu'il n'y a pas de cartons au niveau de la butee carton
		message.psem = &xSem2;
		message.sensor_id=14;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem2,portMAX_DELAY);

		//on envoi la synchro pour ouvrir blocage palettiseur car la butée carton est libre
		//(envoi synchro vers la tâche 1)
		xSemaphoreGive(xSem_butee_carton);

		//puis on les pousse sur la porte
		amsk=poussoir_msk | blocage_entree_pal_msk;
		acmd= poussoir_ON | blocage_entree_pal_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//on regarde si le capteur limite poussoir est à 0 
		//(initialement il est à 1 puis quand il est en cours de poussage il est à 0 et quand il est entierement
		// étiré il repasse à 1, c'est le même fonctionnement pour la porte)
		message.psem = &xSem2;
		message.sensor_id=4;
		message.sensor_state=0;

		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem2,portMAX_DELAY);


		//on regarde si le capteur limite poussoir est à 1 (cela veut dire qu'il est entierement étiré)
		message.psem = &xSem2;
		message.sensor_id=4;
		message.sensor_state=1;

		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem2,portMAX_DELAY);

		//on fait revenir le poussoir
		amsk=poussoir_msk ;
		acmd= poussoir_OFF;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//on attend que le capteur de limite poussoir passe à 0 (cela veut dire qu'il est en cours de transition)
		message.psem = &xSem2;
		message.sensor_id=4;
		message.sensor_state=0;

		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem2,portMAX_DELAY);

		//on attend que le capteur de limite poussoir passe à 1 (cela veut dire qu'il a fini de revenir)
		message.psem = &xSem2;
		message.sensor_id=4;
		message.sensor_state=1;

		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem2,portMAX_DELAY);

		c++; //on incrémente le compteur comptant le nombre de poussage

		if (c==3) //Si on a poussé 3 fois on réalise la suite
		{
			//On va d'abord clamp la série de cartons afin qu'ils soient bien positionnés
			amsk=clamp_msk ;
			acmd= clamp_ON;
			FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
			cm = &commandMessage;
			//envoi du msg
			xQueueSendToBack(xConsoleQueue, &cm, 0);

			//On regarde si le capteur clamp est à 1 (donc que le clampage a bien été fait)
			message.psem = &xSem2;
			message.sensor_id=5;
			message.sensor_state=1;
			// send subscription
			pm = &message;
			xQueueSendToBack(xSubscribeQueue, &pm, 1);
			// xait sem capteur
			xSemaphoreTake(xSem2,portMAX_DELAY);


			//synchro entre la tâche 2 et 3 pour dire que les cartons  sont bien positionné pour l'ouverture de la porte
			xSemaphoreGive(xSem_etage1);

			//on attend un peu le temps que la porte s'ouvre pour déclamper
			vTaskDelay(2000/portTICK_RATE_MS);

			//On déclampe
			amsk=clamp_msk ;
			acmd= clamp_OFF;
			FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
			cm = &commandMessage;
			//envoi du msg
			xQueueSendToBack(xConsoleQueue, &cm, 0);

			c=0;//On remet le compteur à 0 pour recommencer


			//on prend la sémaphore (synchro entre 3 et 2) pour pouvoir renvoyer des cartons car dans la tâche 3
			//on a refermé la porte
			xSemaphoreTake(xSem_etage2,portMAX_DELAY); 

		}
	}
}



/*
 *	Task_3
 *
 * Dans cette tâche on  s'occupe de la distribution de la palette, de la gestion de l'ascenseur, de l'ouverture de la porte et du renvoi 
 * des palettes pleines vers la sortie
 */



void vTask3 (void *pvParameters)
{
	//definition des infos pour la tache read
	subscribe_message_t message;
	subscribe_message_t *pm;

	command_message_t commandMessage;
	command_message_t *cm;
	uint32_t acmd= 0x00000000 ;
	uint32_t amsk= 0x00000000 ;


	//Initialisation des différents actionneurs nécessiares au bon fonctionnement de la tâche 3
	amsk= tapis_distrib_palette_msk|tapis_fin_ON|tapis_pal_vers_asc_msk|remover_msk;
	acmd=  tapis_distrib_palette_ON|tapis_fin_ON|tapis_pal_vers_asc_ON|remover_ON;
	FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
	cm = &commandMessage;
	//envoi du msg
	xQueueSendToBack(xConsoleQueue, &cm, 0);


	while(1)
	{
		// Distribution palette
		amsk=distrib_palette_msk;
		acmd= distrib_palette_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//on attend quelque ms avant d'annuler le renvoi de palette
		vTaskDelay(100/portTICK_RATE_MS);

		//on arrête l'envoi de palettes (envoi d'1 palette seulement)
		amsk=distrib_palette_msk;
		acmd= distrib_palette_OFF;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		// On attend que la palette arrive à l'entrée de l'ascenseur
		message.psem = &xSem3;
		message.sensor_id=13;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On active le tapis charger palette afin de bien placer la palette par rapport à l'ascenseur
		amsk=charger_palette_msk;
		acmd= charger_palette_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//On attend que la palette soit bien mise (i.e que son extremité soit aligné avec le capteur sortie palette)
		message.psem = &xSem3;
		message.sensor_id=10;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On arrete le tapis qui fait avancer la palette
		amsk=charger_palette_msk;
		acmd= charger_palette_OFF;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//On active l'ascenseur pour qu'il monte jusqu'en haut (donc activation d'ascenseur_to_limit et de monter_ascenseur)
		amsk=ascenseur_to_limit_msk| monter_ascenseur_msk;
		acmd= ascenseur_to_limit_ON| monter_ascenseur_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//synchro de la tache 2 vers la tache 3 pour dire que les cartons on été poussé 3 fois
		xSemaphoreTake(xSem_etage1,portMAX_DELAY);

		//On ouvre la porte
		amsk=ascenseur_to_limit_msk|monter_ascenseur_msk |ouverture_porte_msk;
		acmd= ascenseur_to_limit_OFF|monter_OFF|ouverture_porte_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//on regarde si la porte est en cours d'ouverture
		message.psem = &xSem3;
		message.sensor_id=11;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On verifie que la porte a été completement ouverte
		message.psem = &xSem3;
		message.sensor_id=11;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On descend d'un petit étage l'ascenseur pour récuperer la 2e série de cartons
		amsk=descendre_ascenseur_msk;
		acmd= descendre_ascenseur_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//On vérifie que le capteur de l'étage 1 est désactivé pour refermer la porte et éviter d'endommager les cartons
		message.psem = &xSem3;
		message.sensor_id=8;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On ferme la porte
		amsk=ouverture_porte_msk;
		acmd= ouverture_porte_OFF;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//envoi semaphore task 2 (synchro 3 vers 2) pour renvoyer la 2e série de cartons sur la porte car cette derniere est fermée
		xSemaphoreGive (xSem_etage2);

		//reception semaphore task 2 (synchro 2 vers 3) pour re ouvrir la porte car presence de cartons sur porte
		xSemaphoreTake(xSem_etage1,portMAX_DELAY);

		//On ouvre la porte
		amsk=ouverture_porte_msk;
		acmd= ouverture_porte_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);


		//On verifie que la porte est en cours d'ouverture
		message.psem = &xSem3;
		message.sensor_id=11;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On verifie que la porte a bien été ouverte
		message.psem = &xSem3;
		message.sensor_id=11;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On descend la palette jusqu'au rez de chaussée(i.e activation d'ascenseur_to_limit et descendre_ascenseur)
		amsk= ascenseur_to_limit_msk|descendre_ascenseur_msk;
		acmd= ascenseur_to_limit_ON|descendre_ascenseur_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);

		//On verifie que l'ascenseur est au rdc
		message.psem = &xSem3;
		message.sensor_id=6;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);


		//On ferme la porte
		amsk=ouverture_porte_msk;
		acmd= ouverture_porte_OFF;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);


		//On verifie que la porte est en cours de fermeture
		message.psem = &xSem3;
		message.sensor_id=11;
		message.sensor_state=0;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		//On verifie que la porte a bien été fermée
		message.psem = &xSem3;
		message.sensor_id=11;
		message.sensor_state=1;
		// send subscription
		pm = &message;
		xQueueSendToBack(xSubscribeQueue, &pm, 1);
		// xait sem capteur
		xSemaphoreTake(xSem3,portMAX_DELAY);

		on renvoi la synchro vers la tâche 2 pour recommencer le poussage de cartons vers la porte
		xSemaphoreGive(xSem_etage2);

		//On fait avancer la palette vers la sortie
		amsk= ascenseur_to_limit_msk|descendre_ascenseur_msk| charger_palette_msk;
		acmd= ascenseur_to_limit_OFF|descendre_ascenseur_OFF|charger_palette_ON;
		FACTORY_IO_Actuators_Set(acmd,amsk,commandMessage);
		cm = &commandMessage;
		//envoi du msg
		xQueueSendToBack(xConsoleQueue, &cm, 0);


		vTaskDelay(100/portTICK_RATE_MS);
	}

}


/*
 *	Task_Write
 *
 * Cette tâche permet d'activer/desactiver des actionneurs en communiquant avec le DMA
 */

void vTaskWrite (void *pvParameters)
{
	command_message_t *message;
	uint8_t i=0;
	BSP_NVIC_Init();

	while(1)
	{
		//Si l'on reçoit un message de la part des autres tâches pour activer un actionneur
		if (xQueueReceive(xConsoleQueue, &message,portMAX_DELAY)) 
		{

			// on prend le mutex pour protéger le DMA
			xSemaphoreTake(xConsoleMutex, portMAX_DELAY);

			//Dans factoryIO.c le buffer est codé de tel sorte que sa taille est de 7
			//C'est pour ça que l'on fait une boucle for allant de 0 à 6
			for(i=0;i<=6;i++)
			{
				//On  remplit le tableau buffer avec les valeurs du message
				tx_dma_buffer[i]=(*message)[i];
			}

			DMA1_Channel4->CNDTR = i;
			DMA1_Channel4->CCR |= DMA_CCR_EN;

			//start DMA process, when printing finish -> interruption
			USART2->CR3 |= USART_CR3_DMAT;

			xSemaphoreTake(xSem_DMA_TC, portMAX_DELAY);

			DMA1_Channel4->CCR &= ~DMA_CCR_EN;
			USART2->CR3 &= ~USART_CR3_DMAT;
			i=0;

			// on rend le mutex
			xSemaphoreGive(xConsoleMutex);
		}
	}
}


/*
 *	Task_Pub
 * 
 * Cette tâche permet de lire l'état des capteurs
 */

void Task_Pub (void *pvParameters)
{
	uint32_t	sstates=0;

	//tab_suscribe, 0 if no duplicates
	uint8_t doublon=0;

	subscribe_message_t sub_tab[TAB_SUSCRIBE_SIZE];

	// initialisation du tableau
	for (int i=0; i<TAB_SUSCRIBE_SIZE; i++)
	{
		sub_tab[i].psem = NULL; //psem est un pointeur sur l'adresse d'un sémaphore associé à l'une des tâches
		sub_tab[i].sensor_id = 0;//sensor_id  nous indique quel capteur on souhaite voir l'état
		sub_tab[i].sensor_state = 0; //sensor_state nous indique quel état du capteur on veut voir (0 ou 1)
	}

	uint8_t sensor[SENSOR_TABLE_SIZE];
	//On initialise les valeurs de sensors à 0
	for (int i=0; i<SENSOR_TABLE_SIZE; i++)
	{
		sensor[i]=0;
	}

	//Message_queue
	subscribe_message_t *pm;

	portTickType	xLastWakeTime;

	// Initialize timing
	xLastWakeTime = xTaskGetTickCount();

	while(1)
	{
		//attente dans la message queue, non bloquant
		if (xQueueReceive(xSubscribeQueue, &pm, 0))
		{
			doublon = 0;

			//verification de la présence de doublons
			for (int i=0; i<TAB_SUSCRIBE_SIZE; i++)
			{
				if((sub_tab[i].psem == pm->psem) && (sub_tab[i].sensor_id == pm->sensor_id) && (sub_tab[i].sensor_state == pm->sensor_state))
				{
					doublon = 1;
					break;
				}
			}

			//s'il n'y a pas de doublons alors on associe a sub_tab ce que l'on a demandé 
			if (doublon == 0)
			{
				for (int i=0; i<TAB_SUSCRIBE_SIZE; i++)
				{
					if (sub_tab[i].psem == NULL)
					{
						sub_tab[i].psem = pm->psem;
						sub_tab[i].sensor_id = pm->sensor_id;
						sub_tab[i].sensor_state = pm->sensor_state;
						break;
					}
				}
			}
		}



		// Construction d'une représentation d'état de capteurs de 32 bits 

		sstates = 0x00000000;


		sstates |= rx_dma_buffer[1];
		sstates |= (rx_dma_buffer[2] <<8U );
		sstates |= (rx_dma_buffer[3] <<16U);
		sstates |= (rx_dma_buffer[4] <<24U);

		for(int i=0;i<32;i++)
		{
			sensor[i] = (sstates & (1 << i)) >> i;
		}

		// Publish
		//On parcours le tableau des subscriptions 
		for (int i=0; i<TAB_SUSCRIBE_SIZE; i++)
		{
			// et on vérifie que le capteur voulu est dans l'état voulu
			if(sub_tab[i].psem != NULL && sub_tab[i].sensor_state == sensor[sub_tab[i].sensor_id])
			{
				//Si c'est le cas on donne le semaphore
				xSemaphoreGive(*(sub_tab[i].psem));

				//et on remet la ligne changée dans le tableau à 0
				sub_tab[i].sensor_state=0;
				sub_tab[i].sensor_id=0;
				sub_tab[i].psem=NULL;
			}
		}


		// Wait here for 200ms since last wakeup
		vTaskDelayUntil (&xLastWakeTime, (200/portTICK_RATE_MS));
	}
}

/*
 * Clock configuration for the Nucleo STM32F072RB board
 * HSE input Bypass Mode            -> 8MHz
 * SYSCLK, AHB, APB1                -> 48MHz
 * PA8 as MCO with /16 prescaler    -> 3MHz
 */

static void SystemClock_Config()
{
	uint32_t	HSE_Status;
	uint32_t	PLL_Status;
	uint32_t	SW_Status;
	uint32_t	timeout = 0;

	timeout = 1000000;

	// Start HSE in Bypass Mode
	RCC->CR |= RCC_CR_HSEBYP;
	RCC->CR |= RCC_CR_HSEON;

	// Wait until HSE is ready
	do
	{
		HSE_Status = RCC->CR & RCC_CR_HSERDY_Msk;
		timeout--;
	} while ((HSE_Status == 0) && (timeout > 0));

	// Select HSE as PLL input source
	RCC->CFGR &= ~RCC_CFGR_PLLSRC_Msk;
	RCC->CFGR |= (0x02 <<RCC_CFGR_PLLSRC_Pos);

	// Set PLL PREDIV to /1
	RCC->CFGR2 = 0x00000000;

	// Set PLL MUL to x6
	RCC->CFGR &= ~RCC_CFGR_PLLMUL_Msk;
	RCC->CFGR |= (0x04 <<RCC_CFGR_PLLMUL_Pos);

	// Enable the main PLL
	RCC-> CR |= RCC_CR_PLLON;

	// Wait until PLL is ready
	do
	{
		PLL_Status = RCC->CR & RCC_CR_PLLRDY_Msk;
		timeout--;
	} while ((PLL_Status == 0) && (timeout > 0));

	// Set AHB prescaler to /1
	RCC->CFGR &= ~RCC_CFGR_HPRE_Msk;
	RCC->CFGR |= RCC_CFGR_HPRE_DIV1;

	//Set APB1 prescaler to /1
	RCC->CFGR &= ~RCC_CFGR_PPRE_Msk;
	RCC->CFGR |= RCC_CFGR_PPRE_DIV1;

	// Enable FLASH Prefetch Buffer and set Flash Latency
	FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY;

	// Select the main PLL as system clock source
	RCC->CFGR &= ~RCC_CFGR_SW;
	RCC->CFGR |= RCC_CFGR_SW_PLL;

	// Wait until PLL becomes main switch input
	do
	{
		SW_Status = (RCC->CFGR & RCC_CFGR_SWS_Msk);
		timeout--;
	} while ((SW_Status != RCC_CFGR_SWS_PLL) && (timeout > 0));

	// Update SystemCoreClock global variable
	SystemCoreClockUpdate();
}

