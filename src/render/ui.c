#include "cdz/render.h"
#include <string.h>

static void open_screen(CdzUi *u, uint8_t screen) {
    u->previous=u->screen; u->screen=screen; u->selection=0; u->scroll=0;
}
static void move_selection(CdzUi *u, int delta, unsigned count) {
    int next=(int)u->selection+delta;
    if (!count) { u->selection=0; return; }
    while (next<0) next+=(int)count;
    u->selection=(uint8_t)((unsigned)next%count);
}
static CdzResult action_result(CdzUi*u,CdzResult result){
    u->result=(uint8_t)result;
    if(result!=CDZ_OK){u->event=CDZ_EVENT_INVALID;u->event_timer=CDZ_TICK_HZ*3u;}
    return result;
}
void cdz_ui_init(CdzUi *u, uint32_t seed, bool has_save) {
    memset(u,0,sizeof(*u)); u->seed=seed; u->has_save=(uint8_t)has_save;
    u->difficulty=CDZ_REGULAR; u->show_help=1; u->screen=CDZ_SCREEN_TITLE;
}
void cdz_ui_io_result(CdzUi *u,CdzGame *g,uint8_t request,CdzResult result) {
    u->result=(uint8_t)result;
    u->requests&=(uint8_t)~request;
    if (result==CDZ_OK) {
        if (request==CDZ_UI_LOAD) {
            u->has_game=1;u->screen=CDZ_SCREEN_PLAY;u->event=CDZ_EVENT_LOADED;
        } else { u->has_save=1;u->event=CDZ_EVENT_SAVED; }
    } else { u->event=CDZ_EVENT_INVALID; }
    u->event_timer=CDZ_TICK_HZ*3u; u->event_serial=g->event_serial;
}
void cdz_ui_input(CdzUi *u,CdzGame *g,uint32_t keys) {
    uint32_t pressed=keys&~u->last_keys;
    CdzInput input={0,0,0,0,0};
    unsigned count=0;
    bool advanced=false;
    ++u->frame;u->last_keys=keys;
    u->wave_ready=(uint8_t)(g->scenario==CDZ_SCENARIO_BREACH&&g->wave_ready);
    if(u->event_timer) --u->event_timer;
    if(pressed&CDZ_KEY_EXIT) { u->requests|=CDZ_UI_QUIT;return; }
    if(u->has_game && (pressed&CDZ_KEY_SAVE))u->requests|=CDZ_UI_SAVE;
    if(u->has_save && (pressed&CDZ_KEY_LOAD))u->requests|=CDZ_UI_LOAD;
    if(u->has_game && g->mode==CDZ_DEAD && u->screen!=CDZ_SCREEN_TITLE &&
       u->screen!=CDZ_SCREEN_CHARACTER)u->screen=CDZ_SCREEN_DEATH;
    if(pressed&CDZ_KEY_BACK) {
        if(u->screen==CDZ_SCREEN_PLAY)open_screen(u,CDZ_SCREEN_PAUSE);
        else if(u->screen==CDZ_SCREEN_PAUSE)u->screen=CDZ_SCREEN_PLAY;
        else if(u->screen==CDZ_SCREEN_TITLE)u->requests|=CDZ_UI_QUIT;
        else if(u->screen==CDZ_SCREEN_CHARACTER||u->screen==CDZ_SCREEN_CREDITS||u->screen==CDZ_SCREEN_DEATH||
                u->screen==CDZ_SCREEN_ACHIEVEMENTS)u->screen=CDZ_SCREEN_TITLE;
        else if(u->screen==CDZ_SCREEN_ITEM_ACTIONS){u->screen=CDZ_SCREEN_INVENTORY;u->selection=u->context_slot;u->focus=u->context_gear;return;}
        else if(u->screen==CDZ_SCREEN_OPTIONS||u->screen==CDZ_SCREEN_HELP)
            u->screen=u->previous;
        else u->screen=u->has_game?CDZ_SCREEN_PLAY:CDZ_SCREEN_TITLE;
        u->selection=0;return;
    }
    if((pressed&CDZ_KEY_PAUSE)&&u->has_game) {
        u->screen=u->screen==CDZ_SCREEN_PAUSE?CDZ_SCREEN_PLAY:CDZ_SCREEN_PAUSE;
        u->selection=0;return;
    }
    if(u->has_game&&g->mode==CDZ_ALIVE) {
        const uint32_t shortcuts[]={CDZ_KEY_INVENTORY,CDZ_KEY_CRAFT,CDZ_KEY_MAP,CDZ_KEY_PERKS};
        const uint8_t screens[]={CDZ_SCREEN_INVENTORY,CDZ_SCREEN_CRAFT,CDZ_SCREEN_MAP,CDZ_SCREEN_PERKS};
        unsigned i;
        for(i=0;i<4;i++)if(pressed&shortcuts[i]) {
            u->screen=u->screen==screens[i]?CDZ_SCREEN_PLAY:screens[i];
            u->selection=0;u->scroll=0;u->focus=0;return;
        }
    }
    if(pressed&CDZ_KEY_HELP) { open_screen(u,CDZ_SCREEN_HELP);return; }
    switch(u->screen) {
    case CDZ_SCREEN_TITLE:
        count=7;
        if(pressed&CDZ_KEY_UP)move_selection(u,-1,count);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,1,count);
        if(pressed&CDZ_KEY_CONFIRM) switch(u->selection) {
            case 0:open_screen(u,CDZ_SCREEN_CHARACTER);break;
            case 1:if(u->has_game)u->screen=CDZ_SCREEN_PLAY;
                   else if(u->has_save)u->requests|=CDZ_UI_LOAD;
                   break;
            case 2:open_screen(u,CDZ_SCREEN_ACHIEVEMENTS);break;
            case 3:open_screen(u,CDZ_SCREEN_OPTIONS);break;
            case 4:open_screen(u,CDZ_SCREEN_HELP);break;
            case 5:open_screen(u,CDZ_SCREEN_CREDITS);break;
            case 6:u->requests|=CDZ_UI_QUIT;break;
        }break;
    case CDZ_SCREEN_CHARACTER:
        if(pressed&CDZ_KEY_UP)move_selection(u,-1,3);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,1,3);
        if(pressed&(CDZ_KEY_LEFT|CDZ_KEY_RIGHT)) {
            unsigned delta=(pressed&CDZ_KEY_LEFT)?0:2;
            if(u->selection==0)u->character=(uint8_t)((u->character+CDZ_CHARACTER_COUNT+delta-1u)%CDZ_CHARACTER_COUNT);
            if(u->selection==1)u->difficulty=(uint8_t)((u->difficulty+3u+delta-1u)%3u);
            if(u->selection==2)u->scenario=(uint8_t)((u->scenario+CDZ_SCENARIO_COUNT+delta-1u)%CDZ_SCENARIO_COUNT);
        }
        if(pressed&CDZ_KEY_CONFIRM) {
            if(cdz_start(g,u->seed+(u->frame*2654435761UL),(CdzDifficulty)u->difficulty,
               (CdzScenario)u->scenario,(CdzCharacter)u->character)==CDZ_OK){u->has_game=1;u->screen=CDZ_SCREEN_PLAY;}
            else {u->event=CDZ_EVENT_INVALID;u->event_timer=CDZ_TICK_HZ*2u;}
        }break;
    case CDZ_SCREEN_PAUSE:
        if(pressed&CDZ_KEY_UP)move_selection(u,-1,7);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,1,7);
        if(pressed&CDZ_KEY_CONFIRM)switch(u->selection) {
            case 0:u->screen=CDZ_SCREEN_PLAY;break;
            case 1:u->requests|=CDZ_UI_SAVE;break;
            case 2:if(u->has_save)u->requests|=CDZ_UI_LOAD;break;
            case 3:open_screen(u,CDZ_SCREEN_OPTIONS);break;
            case 4:open_screen(u,CDZ_SCREEN_HELP);break;
            case 5:u->screen=CDZ_SCREEN_TITLE;u->selection=0;break;
            case 6:u->requests|=CDZ_UI_QUIT;break;
        }break;
    case CDZ_SCREEN_OPTIONS:
        if(pressed&CDZ_KEY_UP)move_selection(u,-1,4);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,1,4);
        if(pressed&(CDZ_KEY_CONFIRM|CDZ_KEY_LEFT|CDZ_KEY_RIGHT))switch(u->selection) {
            case 0:u->compact_hud^=1;break;
            case 1:u->high_contrast^=1;break;
            case 2:u->show_help^=1;break;
            case 3:u->difficulty=(u->difficulty+1u)%3u;break;
        }break;
    case CDZ_SCREEN_HELP:
        if(pressed&(CDZ_KEY_RIGHT|CDZ_KEY_DOWN|CDZ_KEY_CONFIRM))move_selection(u,1,5);
        if(pressed&(CDZ_KEY_LEFT|CDZ_KEY_UP))move_selection(u,-1,5);
        break;
    case CDZ_SCREEN_INVENTORY:
        count=u->focus?CDZ_EQUIP_COUNT:cdz_inventory_capacity(g);
        if(pressed&CDZ_KEY_SWITCH){u->focus^=1;u->selection=0;}
        if(pressed&CDZ_KEY_LEFT)move_selection(u,-1,count);
        if(pressed&CDZ_KEY_RIGHT)move_selection(u,1,count);
        if(pressed&CDZ_KEY_UP)move_selection(u,u->focus?-1:-6,count);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,u->focus?1:6,count);
        if(u->focus) {
            if(pressed&CDZ_KEY_DROP)action_result(u,cdz_unequip(g,(CdzEquip)u->selection));
        }else{
            if(pressed&CDZ_KEY_FIRE)action_result(u,cdz_equip(g,u->selection));
            if(pressed&CDZ_KEY_DROP)action_result(u,cdz_drop(g,u->selection,1));
        }
        /* Calculator Enter often maps to both CONFIRM and INTERACT. Dispatch
           exactly once, without consuming an item before opening its menu. */
        if(pressed&(CDZ_KEY_CONFIRM|CDZ_KEY_INTERACT)){
            u->context_slot=u->selection;u->context_gear=u->focus;
            open_screen(u,CDZ_SCREEN_ITEM_ACTIONS);
        }
        break;
    case CDZ_SCREEN_ITEM_ACTIONS:
        if(pressed&CDZ_KEY_UP)move_selection(u,-1,9);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,1,9);
        if(pressed&CDZ_KEY_CONFIRM){
            CdzEquip weapon=(u->context_gear&&u->context_slot==CDZ_EQUIP_SIDEARM)?CDZ_EQUIP_SIDEARM:
                (u->context_gear&&u->context_slot==CDZ_EQUIP_GUN)?CDZ_EQUIP_GUN:(CdzEquip)g->player.active_weapon;
            bool selected_gun=u->context_gear&&(u->context_slot==CDZ_EQUIP_GUN||u->context_slot==CDZ_EQUIP_SIDEARM);
            if(selected_gun&&(u->selection==0||u->selection==3)&&g->player.active_weapon!=(unsigned)weapon)cdz_switch_weapon(g);
            switch(u->selection){
                case 0:
                    if(!u->context_gear)action_result(u,cdz_use(g,u->context_slot));
                    else if(u->context_slot==CDZ_EQUIP_HEAD)action_result(u,cdz_toggle_device(g));
                    else if(u->context_slot==CDZ_EQUIP_MELEE)action_result(u,cdz_use_equipped(g,CDZ_EQUIP_MELEE));
                    break;
                case 1:action_result(u,u->context_gear?cdz_unequip(g,(CdzEquip)u->context_slot):cdz_equip(g,u->context_slot));break;
                case 2:if(!u->context_gear)action_result(u,cdz_drop(g,u->context_slot,1));break;
                case 3:action_result(u,cdz_reload(g));break;
                case 4:action_result(u,cdz_eject(g,weapon));break;
                case 5:action_result(u,cdz_detach(g,weapon,0));break;
                case 6:action_result(u,cdz_detach(g,weapon,1));break;
                case 7:action_result(u,cdz_detach(g,weapon,2));break;
                default:break;
            }
            u->screen=g->player.action_ticks?CDZ_SCREEN_PLAY:CDZ_SCREEN_INVENTORY;
            u->selection=u->context_slot;u->focus=u->context_gear;
        }
        break;
    case CDZ_SCREEN_CRAFT:
        if(pressed&CDZ_KEY_UP)move_selection(u,-1,CDZ_RECIPE_COUNT);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,1,CDZ_RECIPE_COUNT);
        if(pressed&CDZ_KEY_CONFIRM){
            if(action_result(u,cdz_craft(g,(CdzRecipe)u->selection))==CDZ_OK&&g->player.action_ticks)u->screen=CDZ_SCREEN_PLAY;
        }
        break;
    case CDZ_SCREEN_PERKS:
        if(pressed&CDZ_KEY_UP)move_selection(u,-1,CDZ_PERK_COUNT);
        if(pressed&CDZ_KEY_DOWN)move_selection(u,1,CDZ_PERK_COUNT);
        if(pressed&CDZ_KEY_CONFIRM)action_result(u,cdz_learn_perk(g,(CdzPerk)u->selection));
        break;
    case CDZ_SCREEN_MAP:
        if(pressed&CDZ_KEY_CONFIRM)action_result(u,cdz_travel(g));
        break;
    case CDZ_SCREEN_DEATH:
        if(pressed&CDZ_KEY_CONFIRM){open_screen(u,CDZ_SCREEN_CHARACTER);}
        break;
    case CDZ_SCREEN_PLAY:
        input.move_x=(int8_t)(((keys&CDZ_KEY_RIGHT)!=0)-((keys&CDZ_KEY_LEFT)!=0));
        input.move_y=(int8_t)(((keys&CDZ_KEY_DOWN)!=0)-((keys&CDZ_KEY_UP)!=0));
        input.aim_x=input.move_x;input.aim_y=input.move_y;
        if(keys&CDZ_KEY_FIRE)input.buttons|=CDZ_BTN_FIRE;
        if(keys&CDZ_KEY_MELEE)input.buttons|=CDZ_BTN_MELEE;
        if(keys&CDZ_KEY_RUN)input.buttons|=CDZ_BTN_RUN;
        if(keys&CDZ_KEY_SNEAK)input.buttons|=CDZ_BTN_SNEAK;
        if(pressed&(CDZ_KEY_INTERACT|CDZ_KEY_CONFIRM))input.buttons|=CDZ_BTN_INTERACT;
        if(pressed&CDZ_KEY_RELOAD)input.buttons|=CDZ_BTN_RELOAD;
        if(pressed&CDZ_KEY_SWITCH)cdz_switch_weapon(g);
        cdz_step(g,&input);advanced=true;break;
    default:break;
    }
    if(!advanced&&u->has_game&&(u->screen==CDZ_SCREEN_PLAY||u->screen==CDZ_SCREEN_INVENTORY||
       u->screen==CDZ_SCREEN_CRAFT||u->screen==CDZ_SCREEN_PERKS||u->screen==CDZ_SCREEN_MAP||u->screen==CDZ_SCREEN_ITEM_ACTIONS))
        cdz_step(g,&input);
    if(g->event_serial!=u->event_serial) {
        u->result=0;
        u->event=g->event;u->event_serial=g->event_serial;u->event_timer=CDZ_TICK_HZ*3u;
    }
    u->wave_ready=(uint8_t)(g->scenario==CDZ_SCENARIO_BREACH&&g->wave_ready);
}

uint32_t cdz_ui_touch(CdzUi *u,int x,int y,int w,int h) {
    int old=u->selection;
    if(x<0||y<0||x>=w||y>=h)return 0;
    if(u->screen==CDZ_SCREEN_PLAY) {
        int wave_y=h>360?70:52;
        if(u->wave_ready&&x>=w/2-62&&x<w/2+62&&y>=wave_y&&y<wave_y+20)return CDZ_KEY_MELEE;
        if(h>360&&y>=24&&y<40){
            static const uint32_t keys[]={CDZ_KEY_PAUSE,CDZ_KEY_INVENTORY,CDZ_KEY_CRAFT,CDZ_KEY_MAP,CDZ_KEY_PERKS};
            return keys[(unsigned)x*5u/(unsigned)w];
        }
        if(y<(h>360?40:22)) {
            if(x<w/4)return CDZ_KEY_PAUSE;
            if(x<w/2)return CDZ_KEY_INVENTORY;
            if(x<w*3/4)return CDZ_KEY_MAP;
            return CDZ_KEY_PERKS;
        }
        if(h>360&&y>=h-90&&y<h-30){
            if(x<96){if(x<30)return CDZ_KEY_LEFT;if(x>64)return CDZ_KEY_RIGHT;return y<h-60?CDZ_KEY_UP:CDZ_KEY_DOWN;}
            if(x>w-50)return CDZ_KEY_FIRE;
            if(x>w-100)return CDZ_KEY_INTERACT;
            return y<h-60?CDZ_KEY_SWITCH:CDZ_KEY_RELOAD;
        }
        if(y>h-48) {
            if(x<96) {
                if(x<32)return CDZ_KEY_LEFT;
                if(x>64)return CDZ_KEY_RIGHT;
                return y<h-24?CDZ_KEY_UP:CDZ_KEY_DOWN;
            }
            if(x>w-50)return CDZ_KEY_FIRE;
            if(x>w-100)return CDZ_KEY_INTERACT;
            return CDZ_KEY_SWITCH;
        }
        if(y<h/2-24)return CDZ_KEY_UP;
        if(y>h/2+24)return CDZ_KEY_DOWN;
        return x<w/2?CDZ_KEY_LEFT:CDZ_KEY_RIGHT;
    }
    if(y<24&&x>w-36)return CDZ_KEY_BACK;
    if(u->screen==CDZ_SCREEN_INVENTORY) {
        int gx=12,gy=48,cell=(w-24)/6,rowh=h<230?28:32;
        if(u->focus&&y>=48&&y<48+CDZ_EQUIP_COUNT*15){u->selection=(uint8_t)((y-48)/15);return old==u->selection?CDZ_KEY_CONFIRM:0;}
        if(y>=gy&&y<gy+4*rowh&&x>=gx&&x<gx+6*cell){
            u->focus=0;u->selection=(uint8_t)(((y-gy)/rowh)*6+(x-gx)/cell);
            return old==u->selection?CDZ_KEY_CONFIRM:0;
        }
        if(y>h-26){if(x<w/3)return CDZ_KEY_INTERACT;if(x<w*2/3)return CDZ_KEY_SWITCH;return CDZ_KEY_CONFIRM;}
    }
    if(u->screen==CDZ_SCREEN_CHARACTER) {
        if(y>h-48)return CDZ_KEY_CONFIRM;
        if(y>=76&&y<163){u->selection=(uint8_t)((y-76)/29);return x<w/2?CDZ_KEY_LEFT:CDZ_KEY_RIGHT;}
        return 0;
    }
    if(u->screen==CDZ_SCREEN_TITLE||u->screen==CDZ_SCREEN_PAUSE) {
        int start=u->screen==CDZ_SCREEN_TITLE?h/2-(h<230?24:22):44;
        int rowh=u->screen==CDZ_SCREEN_TITLE&&h<230?17:18;
        int row=(y-start)/rowh;
        if(y>=start&&row<7){u->selection=(uint8_t)row;return old==row?CDZ_KEY_CONFIRM:0;}
    }
    if(u->screen==CDZ_SCREEN_ITEM_ACTIONS){int row=(y-47)/17;if(y>=47&&row<9){u->selection=(uint8_t)row;return old==row?CDZ_KEY_CONFIRM:0;}}
    if(u->screen==CDZ_SCREEN_CRAFT||u->screen==CDZ_SCREEN_PERKS){
        int rh=u->screen==CDZ_SCREEN_CRAFT?20:25,start=u->screen==CDZ_SCREEN_CRAFT?40:54;
        unsigned rows=(unsigned)(h-(u->screen==CDZ_SCREEN_CRAFT?96:98))/(unsigned)rh;
        unsigned first=u->selection>=rows?u->selection-rows+1u:0u;
        unsigned count=u->screen==CDZ_SCREEN_CRAFT?CDZ_RECIPE_COUNT:CDZ_PERK_COUNT;
        if(y>=start-4&&y<start+(int)rows*rh){unsigned row=first+(unsigned)(y-start+4)/(unsigned)rh;
            if(row<count){u->selection=(uint8_t)row;return old==(int)row?CDZ_KEY_CONFIRM:0;}}
    }
    if(u->screen==CDZ_SCREEN_OPTIONS&&y>=43&&y<151){u->selection=(uint8_t)((y-43)/27);return old==u->selection?CDZ_KEY_CONFIRM:0;}
    if(y>h-30)return x<w/3?CDZ_KEY_BACK:x<w*2/3?CDZ_KEY_DOWN:CDZ_KEY_CONFIRM;
    return y<h/2?CDZ_KEY_UP:CDZ_KEY_DOWN;
}
