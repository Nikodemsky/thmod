#include "stdafx.h"
#include "OptionsMenu.h"

Menu* CurrentMenuItem;
Menu* CurrentMenuWindowPtr;
void(__cdecl * MainMenuHandlerPtr)();
char* Hf_logo3CELPtr;
char* FontSpriteBig;
char* PentSpinCELPtr;
char* OptionCELPtr;
char* OptbarCELPtr;
char PentagramFrameCount;
char LogoFrameCount;
int CurMenuSize;
bool IsMenuVisible;
i64 OldTickCount2;
i64 OldTickCount3;

//----- (0041B279) -------------------------------------------------------- menu
void SelectMainMenu()
{
	void(__cdecl * mainMenuHandler)();
	Menu* mainMenu;
	if( MaxCountOfPlayersInGame == 1 && !(Players[CurrentPlayerIndex].gameChanger & BIT(GC_1_AUTO_SAVE)) && !(Players[CurrentPlayerIndex].gameChanger & BIT(GC_26_ASCETICISM))){
		mainMenuHandler = SPMainMenuHandler;
		mainMenu = SPMainMenu;
	}else{
		mainMenuHandler = MPMainMenuHandler;
		mainMenu = MPMainMenu;
	}
	Tooltip_Clear();
	Menu_SetupMenuWindow(mainMenu, mainMenuHandler);
	EscHandle();
}

//----- (0041B2A2) -------------------------------------------------------- menu
void SPMainMenuHandler()
{
	Menu_SetItemAvailability(&SPMainMenu[3], gbValidSaveFile);
	bool isSaveGameEnabled = 0;
		
	// (th4) GM_DARK_CAMPAIGN saves like Easy. It matters that the mode is listed here and not
	// left to the "!Dungeon->isQuest" fallback: the Hideout and every campaign mission are
	// QUEST floors, so without this the Save Game item would be greyed out everywhere.
	if( Players[CurrentPlayerIndex].CurAction != PCA_8_DEATH
	 && (NoChances() /*(thmod)*/ || (SaveAlwaysEnabled || is(GameMode, GM_EASY) || !Dungeon->isQuest) && IsSaveAndLeavingEnabled()) && !IsPlayerDead  && EnforceNoSave == false ){
		isSaveGameEnabled = 1;
	}

	Menu_SetItemAvailability(&SPMainMenu[0], isSaveGameEnabled );
	Menu_SetItemAvailability(&SPMainMenu[1], 1);
	Menu_SetItemAvailability(&SPMainMenu[2], 1);
	Menu_SetItemAvailability(&SPMainMenu[4], 1);
	SPMainMenu[0].NamePtr = (char*)L("Save Game");
	SPMainMenu[1].NamePtr = (char*)L("Setup");
	SPMainMenu[2].NamePtr = (char*)L("New Game");
	SPMainMenu[3].NamePtr = (char*)L("Load Game");
	SPMainMenu[4].NamePtr = (char*)L("Quit");
    SPMainMenu[2].FuncPtr = NewGameMenuHandler;

	if (GameMode == GM_IRONMAN) {
		Menu_SetItemAvailability(&SPMainMenu[0], 0);
		Menu_SetItemAvailability(&SPMainMenu[2], 1);
		Menu_SetItemAvailability(&SPMainMenu[3], 0);
		Menu_SetItemAvailability(&SPMainMenu[4], 0);
		SPMainMenu[2].NamePtr = (char*)L("Murder Hero");
		SPMainMenu[2].FuncPtr = MurderHeroMenuHandler;		
		int ironman_saverate = 4;
		GetIronmanSaverate(ironman_saverate);
		if (
			(!Dungeon->isQuest || (Dungeon >= DUN_60_HAUNTED_LABYRINTH && Dungeon <= DUN_108_ARCANE_PRISON))
			&& Dungeon != DUN_0_TOWN
			&& (DUNGEON)Dungeon % ironman_saverate == 0 // TODO: change to save flag in Dungeons
			&& GetNumberOfObjectsInDungeon() <= MaxIronmanObjects
			&& GetNumberOfMonstersInDungeon() == 0
			&& Players[CurrentPlayerIndex].CurAction != PCA_8_DEATH
			&& !IsPlayerDead
			) {
			SPMainMenu[4].NamePtr = (char*)L("Save & Quit");
			Menu_SetItemAvailability(&SPMainMenu[4], 1); 
		}
	}
	else if (GameMode == GM_SURVIVAL) {
		Menu_SetItemAvailability(&SPMainMenu[0], 0);
		Menu_SetItemAvailability(&SPMainMenu[2], 1);
		Menu_SetItemAvailability(&SPMainMenu[3], gbValidSaveFile);
		isSaveGameEnabled = (Players[CurrentPlayerIndex].CurAction != PCA_8_DEATH
			&& !IsPlayerDead
			&& GetNumberOfObjectsInDungeon() <= MaxIronmanObjects
			&& GetNumberOfMonstersInDungeon() == 0
			&& EnforceNoSave == false)
			|| SaveAlwaysEnabled;
		Menu_SetItemAvailability(&SPMainMenu[0], isSaveGameEnabled);
	}
	else if( GameMode == GM_NIGHTMARE || GameMode == GM_SPEEDRUN){
		EnforceNoSave = ! UberDiabloKilled; 
		Menu_SetItemAvailability(&SPMainMenu[0], 0);
		Menu_SetItemAvailability(&SPMainMenu[3], 0);
		Menu_SetItemAvailability(&SPMainMenu[4], 0);
		SPMainMenu[2].NamePtr = (char*)L("Abandon Game");
		SPMainMenu[2].FuncPtr = MurderHeroMenuHandler;
		Menu_SetItemAvailability(&SPMainMenu[2], 1);
	}else if( GameMode == GM_HARDCORE ){
		if( Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead ){
			Menu_SetItemAvailability(&SPMainMenu[0], 0);
			Menu_SetItemAvailability(&SPMainMenu[2], 1);
			Menu_SetItemAvailability(&SPMainMenu[3], 0);
			Menu_SetItemAvailability(&SPMainMenu[4], 0);
			SPMainMenu[2].NamePtr = (char*)L("Murder Hero");
			SPMainMenu[2].FuncPtr = MurderHeroMenuHandler;
		}
		else if (IsSomeMonstersActivated()) {
			Menu_SetItemAvailability(&SPMainMenu[0], 0);
			Menu_SetItemAvailability(&SPMainMenu[2], 0);
			Menu_SetItemAvailability(&SPMainMenu[3], 0);
			Menu_SetItemAvailability(&SPMainMenu[4], 0);
		}
		else {
			Menu_SetItemAvailability(&SPMainMenu[0], isSaveGameEnabled);
			Menu_SetItemAvailability(&SPMainMenu[2], 1);
			Menu_SetItemAvailability(&SPMainMenu[3], gbValidSaveFile);
			Menu_SetItemAvailability(&SPMainMenu[4], 1);
		}
	}
	if( is( GameMode, GM_NIGHTMARE, GM_SPEEDRUN, GM_IRONMAN ) && UberDiabloKilled ){
		SPMainMenu[ 4 ].NamePtr = (char*)L("Save & Quit");
		Menu_SetItemAvailability( &SPMainMenu[ 4 ], 1 );
	}
}

void MurderHeroMenuHandlerMurderHeroMenuHandler()// wtf ?
{

}

//----- (007102E4) -------------------------------------------------------- menu
void __fastcall MpRestartAvailability( Menu* menuItem, int isActivated )
{
	if( Dungeon != DUN_0_TOWN || isActivated ){
		menuItem->Flags &= ~MENU_ENABLED;
	}else{
		menuItem->Flags |= MENU_ENABLED;
	}
}

//----- (0041B2E0) -------------------------------------------------------- menu
void MPMainMenuHandler()
{
	MpRestartAvailability(&MPMainMenu[1], IsPlayerDead);
	Menu_SetItemAvailability(&MPMainMenu[2], IsPlayerDead);
	MpRestartAvailability(&MPMainMenu[3], IsPlayerDead);
	MPMainMenu[0].NamePtr = (char*)L("Setup");
	MPMainMenu[1].NamePtr = (char*)L("New Game");
	MPMainMenu[2].NamePtr = (char*)L("Restart In Town");
	MPMainMenu[3].NamePtr = (char*)L("Quit");
    MPMainMenu[1].FuncPtr = NewGameMenuHandler;

	if (is(GameMode, GM_NORMAL, GM_HARD)) {
		if ( (Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead) && Players[CurrentPlayerIndex].gameChanger & BIT(GC_26_ASCETICISM)) {
			Menu_SetItemAvailability(&MPMainMenu[2], 0);
			Menu_SetItemAvailability(&MPMainMenu[1], 1);
			Menu_SetItemAvailability(&MPMainMenu[3], 1);
		}
	}
	else if (GameMode == GM_IRONMAN) {
	//	if (Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead) {
            Menu_SetItemAvailability(&MPMainMenu[1], 1);
            Menu_SetItemAvailability(&MPMainMenu[2], 0);
			Menu_SetItemAvailability(&MPMainMenu[3], 0);
			
			MPMainMenu[1].NamePtr = (char*)L("Murder Hero");
			MPMainMenu[1].FuncPtr = MurderHeroMenuHandler;
			if (Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead) {
			}
			else {
				int ironman_saverate = 4;
				GetIronmanSaverate(ironman_saverate);
				if( Dungeon != DUN_0_TOWN && (DUNGEON)Dungeon % ironman_saverate == 0 // TODO: change to save flag in Dungeons
				 && GetNumberOfObjectsInDungeon() <= MaxIronmanObjects && GetNumberOfMonstersInDungeon() == 0) {
					MPMainMenu[3].NamePtr = (char*)L("Save & Quit");
					Menu_SetItemAvailability(&MPMainMenu[1], 0);
					Menu_SetItemAvailability(&MPMainMenu[3], 1);
				}
			}
	}
	else if (GameMode == GM_SURVIVAL) {
		//	if (Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead) {
		Menu_SetItemAvailability(&MPMainMenu[1], 0); // no new game
		Menu_SetItemAvailability(&MPMainMenu[2], 0); // no restart
		Menu_SetItemAvailability(&MPMainMenu[3], 0); // no quit

		//MPMainMenu[1].NamePtr = (char*)L("Murder Hero");
		//MPMainMenu[1].FuncPtr = MurderHeroMenuHandler;
		if (Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead) {
			Menu_SetItemAvailability(&MPMainMenu[1], 1);
		}
		else {
			if( /*Dungeon != DUN_0_TOWN &&*/ (DUNGEON)Dungeon % 1 == 0 && GetNumberOfObjectsInDungeon() <= MaxIronmanObjects && GetNumberOfMonstersInDungeon() == 0) {
				MPMainMenu[3].NamePtr = (char*)L("Quit");
				Menu_SetItemAvailability(&MPMainMenu[1], 1);
				Menu_SetItemAvailability(&MPMainMenu[3], 1);
			}
		}
	}
	else if (GameMode == GM_NIGHTMARE || GameMode == GM_SPEEDRUN) {
		EnforceNoSave = ! UberDiabloKilled;
		Menu_SetItemAvailability(&MPMainMenu[0], 1);

        MPMainMenu[1].NamePtr = (char*)L("Abandon Game");
        MPMainMenu[1].FuncPtr = MurderHeroMenuHandler;
        Menu_SetItemAvailability(&MPMainMenu[1], 1);

		Menu_SetItemAvailability(&MPMainMenu[2], 0);
		Menu_SetItemAvailability(&MPMainMenu[3], 0);
	}

	else if (GameMode == GM_HARDCORE) {
		if (Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead) {
            Menu_SetItemAvailability(&MPMainMenu[1], 1);
            MPMainMenu[1].NamePtr = (char*)L("Murder Hero");
            MPMainMenu[1].FuncPtr = MurderHeroMenuHandler;

			Menu_SetItemAvailability(&MPMainMenu[2], 0);
			Menu_SetItemAvailability(&MPMainMenu[3], 0);
		}
	}
	if( is( GameMode, GM_NIGHTMARE, GM_SPEEDRUN, GM_IRONMAN ) && UberDiabloKilled ){
		MPMainMenu[ 3 ].NamePtr = (char*)L("Save & Quit");
		Menu_SetItemAvailability( &MPMainMenu[ 1 ], 0 );
		Menu_SetItemAvailability( &MPMainMenu[ 3 ], 1 );
	}
}

//----- (0041B2F0) -------------------------------------------------------- menu
void ResetMainMenu()
{
	Menu_SetupMenuWindow(0, 0);
}

//----- (0041B2F9) -------------------------------------------------------- menu
void ToggleMenu()
{
	Speech_IsPanelVisible = 0; 
	if( IsGameMenuActive() ){
		ResetMainMenu();
	}else{
		SelectMainMenu();
	}
	PlayGlobalSound(S_75_I_TITLEMOV);
}

//----- (0041B311) -------------------------------------------------------- menu
void __fastcall NewGameMenuHandler(int a1, int a2)
{
	for( int i = 0; i < PlayersMax_4; ++i ){
		Players[i].CurAction = PCA_11_QUIT;
		Players[i].notHittableInTransition = 1;
		PlayersSpellcastQueue[i] = {};
	}
	PlayerWall = {};
	IsPlayerDead = 0;
	DrawNotGameplayScreen(1);
	gbRunGame = 0;
	ResetMainMenu();
}

void __fastcall MurderHeroMenuHandler(int a1, int a2)
{
    MurderConfirmationMenu[0].NamePtr = (char*)L("Press F12");
    MurderConfirmationMenu[1].NamePtr = (char*)L("to confirm");
    MurderConfirmationMenu[2].NamePtr = (char*)L("hero murder");
    MurderConfirmationMenu[3].NamePtr = (char*)L("Previous Menu");
    Menu_SetupMenuWindow(MurderConfirmationMenu, 0);
}

void __fastcall NullMenuHandler(int a1, int a2)
{
}

//----- (th2) -------------------------------------------------------------
void MurderHeroInGame()
{
	InstantMurderHero = (is(GameMode, GM_NIGHTMARE, GM_SPEEDRUN, GM_IRONMAN)
		|| (GameMode == GM_HARDCORE && (Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead)));
	strcpy(MurderHeroName, Players[CurrentPlayerIndex].playerName);
	// (th4) Arm the murder for THIS hero's exact save, not just its name: the single- and
	// multiplayer lists are separate save files, and names repeat (Ironman players reuse
	// them). CharSlots.cpp LoadCharSlots only deletes the slot in the list that matches both.
	MurderHeroSlot = GetSlotByHeroName(Players[CurrentPlayerIndex].playerName);
	MurderHeroMulti = MaxCountOfPlayersInGame != 1;
	if( UberDiabloKilled ) InstantMurderHero = false;
	for( int i = 0; i < PlayersMax_4; ++i ){
		Players[i].CurAction = PCA_11_QUIT;
		Players[i].notHittableInTransition = 1;
	}
	IsPlayerDead = 0;
	DrawNotGameplayScreen(1);
	gbRunGame = 0;
	ResetMainMenu();
}

//----- (0041B365) -------------------------------------------------------- menu
void __fastcall ExitGameMenuHandler(int a1, int a2)
{
	if( GameMode == GM_IRONMAN ){
		if( Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead ){
		}else{
			// TODO: continue here, change to save flag in Dungeons
			int ironman_saverate = 4;
			GetIronmanSaverate(ironman_saverate);
			if( (DUNGEON)Dungeon % ironman_saverate == 0 && GetNumberOfObjectsInDungeon() <= MaxIronmanObjects && GetNumberOfMonstersInDungeon() == 0 ){
				if( MaxCountOfPlayersInGame == 1 ){
					if( Cur.GraphicsID == CM_1_NORMAL_HAND ) SaveGameMenuHandler(0, 0); else return;
				}
			}
		}
	}
	if( is( GameMode, GM_NIGHTMARE, GM_SPEEDRUN, GM_IRONMAN ) && UberDiabloKilled ){
		if( Cur.GraphicsID == CM_1_NORMAL_HAND ) SaveGameMenuHandler(0, 0); else return;
	}
	NewGameMenuHandler(a1, a2);
	gbRunGameResult = UberDiabloKilled || is(GameMode, GM_NIGHTMARE, GM_SPEEDRUN, GM_IRONMAN); // 0;
}

//----- (0041B372) -------------------------------------------------------- menu
void __fastcall LoadGameMenuHandler(int a1, int a2)
{
	PlayersSpellcastQueue[CurrentPlayerIndex] = {};
	PlayerWall[CurrentPlayerIndex] = {};
	ProcHandler prevHandler = SetWindowProc(DisableInputWindowProc);
	ResetMainMenu();
	SetCursorGraphics(CM_0_INVISIBLE);
	AddOnScreenMessage(OM_10_Loading);
	MainDrawFunc();
	LoadGame(0); // load from ingame menu
	Scroll.dir = 0;
	ClearOnScreenMessages();
	PaletteFadeOut(8);
	IsPlayerDead = 0;
	MainDrawFunc();
	PaletteFadeIn(8);
	SetCursorGraphics(CM_1_NORMAL_HAND);
	HandleSystemMessage();
	SetWindowProc(prevHandler);
	MouseButtonPressed = MBP_0_NONE; OldMouseButtonPressed = MBP_0_NONE; // prevent autoclick after load
}

//----- (0041B3F0) -------------------------------------------------------- menu
void __fastcall SaveGameMenuHandler(int a1, int a2)
{
	if( Cur.GraphicsID == CM_1_NORMAL_HAND ){
		if( Players[CurrentPlayerIndex].CurAction == PCA_8_DEATH || IsPlayerDead ){
			ResetMainMenu();
		}else{
			ProcHandler prevHandler = SetWindowProc(DisableInputWindowProc);
			SetCursorGraphics(CM_0_INVISIBLE);
			ResetMainMenu();
			AddOnScreenMessage(OM_11_Saving);
			MainDrawFunc();
			SaveGame();
			ClearOnScreenMessages();
			SetCursorGraphics(CM_1_NORMAL_HAND);
			HandleSystemMessage();
			SetWindowProc(prevHandler);
		}
		MouseButtonPressed = MBP_0_NONE; OldMouseButtonPressed = MBP_0_NONE; // prevent autoclick after save
	}
}

//----- (0041B48B) -------------------------------------------------------- menu
void __fastcall RestartMenuHandler(int a1, int a2)
{
	if( NetPlayerCount == 1 || true ){ // (rt) in th1 multiplayer we are also restored in town
        NetSendCmd( 1, CMD_91_RETOWN );
	}else{
        NetSendCmdParam1( 1, CMD_26_RESURRECT, CurrentPlayerIndex );
	}
}

//----- (0041B495) -------------------------------------------------------- menu
void __fastcall SetupMenuHandler(int a1, int a2)
{
	OptionsMenu_Open();
}
