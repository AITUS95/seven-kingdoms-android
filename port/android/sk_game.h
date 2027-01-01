/*
 * Seven Kingdoms Android port: game-side accessors for the phone touch layer (U2).
 *
 * Defined in the patched game sources (patches/7kaa/0011-android-touch-orders.patch):
 *   sk_game_tap_is_command  OPOWER.cpp  (Power::choose_cursor, the game's own hover-cursor logic)
 *   sk_game_request         OPOWER.cpp  (queue a selection action)
 * and in patches/7kaa/0013-android-touch-assist.patch: sk_game_get_context, sk_game_place_*, sk_game_snap_to_unit.
 *   sk_game_run_pending     OPOWER.cpp  (called from Sys::detect_view, OSYS2.cpp, where the game may redraw)
 */
#ifndef SK_GAME_H
#define SK_GAME_H

#ifdef __ANDROID__

// Would the game treat a RIGHT click at logical point (lx,ly) as an order for the current selection (move, attack,
// assign/station into a firm or town, board a ship, ...)? 1 = yes, 0 = no (select; also: nothing selected, selection
// not the player's own units, a command such as build/settle is pending, not in the normal map view, point outside
// the map view). Read-only.
int sk_game_tap_is_command(int lx, int ly);

// Selection actions run by the game itself, on the game's own thread inside Sys::detect_view.
enum SkGameAction
{
	SK_ACT_DESELECT = 1,     // Power::reset_selection() + info.disp()
	SK_ACT_GROUP_SELECT,     // GroupSelect::select_grouped_units(arg)   (same as the Alt+n key)
	SK_ACT_GROUP_ASSIGN,     // GroupSelect::group_units(arg)            (same as the Ctrl+n key)
	SK_ACT_CANCEL_COMMAND,   // drop the pending command (build, settle, ...)
	SK_ACT_EXIT_FIRM,        // the highlighted worker or overseer of the selected own firm leaves it
};
void sk_game_request(int action, int arg);
void sk_game_run_pending(void);

// Pending commands that are placed on the map with a preview first.
enum SkPlace { SK_PLACE_NONE = 0, SK_PLACE_BUILD, SK_PLACE_SETTLE, SK_PLACE_CAST };

// What the player can do right now on the main map. All zero when the map does not take input.
struct SkGameContext
{
	int command;            // Power::command_id (0 = none)
	int place;              // SkPlace
	int place_w, place_h;   // footprint, tiles
	int top_x, top_y;       // engine view origin, tiles
	int map_w, map_h;       // world size, tiles
	int can_exit;           // SK_ACT_EXIT_FIRM would send somebody out
	int units_selected;     // own units are selected
	int tutorial;           // a training lesson is running: its text covers the top of the map
};
void sk_game_get_context(SkGameContext *c);

int sk_game_place_valid(int xLoc, int yLoc);        // can the pending command go with its top-left tile here?
int sk_game_place_joins_town(int xLoc, int yLoc);   // pending "settle" and an own town on this tile?

// The other way round, defined in sk_touch.cpp: top-left tile of the placement preview. ZoomMatrix draws the preview there
// instead of under the mouse cursor. Returns 0 when nothing is being placed.
int sk_touch_preview_tile(int *xLoc, int *yLoc);

// Help descriptions (Help::should_disp / disp_help), defined in sk_touch.cpp: was a control outside the map
// long-pressed (1 until the touch that closes the description), and "a description is on screen for it".
int  sk_touch_help_wanted(void);
void sk_touch_help_shown(void);

// Tap tolerance: move a tap that hit nothing onto an own, unselected unit within `radius` game px. 1 = moved.
int sk_game_snap_to_unit(int *lx, int *ly, int radius);

#endif // __ANDROID__

#endif // SK_GAME_H
