#pragma once

// (thmod) The options window of the in-game menu (Setup): sections on the left, options on the right, a description
// at the bottom. It is a Menu like the others for the rest of the game (CurrentMenuWindowPtr), so pausing, the
// gamepad and the panels behave as with the ESC menu. A change works at once and is saved to config.ini.

void OptionsMenu_Open();
bool OptionsMenu_IsOpen();
void OptionsMenu_Draw();                      // instead of the rows of Menu_Draw
int  OptionsMenu_Key( int key );              // Menu_DispatchKey
int  OptionsMenu_MouseButton( bool isDown );  // Menu_CheckMouseClick
void OptionsMenu_MouseMove();                 // Menu_ItemMouseClick
void OptionsMenu_Wheel( int delta );          // OnMouseWheel
void OptionsMenu_Update();                    // main loop, between two frames: a new resolution or window mode
void OptionsMenu_SaveNow();                   // write the last changes; when any menu window opens or closes
void OptionsMenu_ApplyOnLoad();               // FreeGame: the options that must not change under a loaded hero
void OptionsMenu_Free();                      // FreeMenuGraphics

void Menu_DrawLogo( int y );                  // MenuEngine.cpp: the logo above the ESC menu and this window
