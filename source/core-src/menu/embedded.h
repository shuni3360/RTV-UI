#pragma once
#include <ISmmPlugin.h>
#include "tora_api.h"
bool RTVUI_Load(PluginId,ISmmAPI*,char*,size_t,bool);
void RTVUI_Unload();
void RTVUI_Map(const char*);
void RTVUI_EndMap();
IToraHud* RTVUI_Renderer();
