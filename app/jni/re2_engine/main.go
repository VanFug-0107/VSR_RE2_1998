package main

import "C"
import (
	"fmt"
	"runtime"
	"os"

	"github.com/OpenBiohazard2/OpenBiohazard2/client"
	"github.com/OpenBiohazard2/OpenBiohazard2/game"
	"github.com/OpenBiohazard2/OpenBiohazard2/render"
	"github.com/OpenBiohazard2/OpenBiohazard2/resource"
	"github.com/OpenBiohazard2/OpenBiohazard2/state"
	"github.com/OpenBiohazard2/OpenBiohazard2/ui"
	"github.com/OpenBiohazard2/OpenBiohazard2/ui_render"
)

var (
gWindow *client.WindowHandler
gRender *render.RenderDef
gGame   *game.GameDef
gState  *state.GameStateManager
gInputs map[string]interface{}
gReady  bool
)

func writeLog(m string) {
f, err := os.OpenFile("/sdcard/Download/re2_log.txt", os.O_CREATE|os.O_WRONLY|os.O_APPEND, 0666)
if err == nil {
f.WriteString(m + "\n")
f.Close()
}
}

//export NativeInit
func NativeInit(width, height C.int) {
runtime.LockOSThread()
os.Remove("/sdcard/Download/re2_log.txt")
defer func() {
if r := recover(); r != nil {
writeLog(fmt.Sprintf("PANIC in NativeInit: %v", r))
}
}()

writeLog(fmt.Sprintf("1. NativeInit %dx%d", int(width), int(height)))
gWindow = client.NewWindowHandler(int(width), int(height), "VSR_RE2_1998")

if err := resource.ValidateFilesExist(); err != nil {
writeLog("2. Missing file: " + err.Error())
return
}
	os.Chdir("/sdcard/VSR_RE2_1998")
	writeLog("2. Files & Shaders OK")

gRender = render.InitRenderer(int(width), int(height))
writeLog("3. InitRenderer OK")

gGame = game.NewGame(1, 0, 0)
gState = state.NewGameStateManager()
writeLog("4. GameStateManager OK")

mainGameStateInput, err := state.NewMainGameStateInput(gRender, gGame)
if err != nil {
writeLog("5. MainGameState error: " + err.Error())
return
}
inventoryStateInput, err := state.NewInventoryStateInput(gRender)
if err != nil {
writeLog("5. InventoryState error: " + err.Error())
return
}
gInputs = map[string]interface{}{
"mainGame":    mainGameStateInput,
"mainMenu":    &state.MainMenuStateInput{RenderDef: gRender, UIRenderer: ui_render.NewUIRenderer(gRender), Menu: ui.NewMenu(4)},
"specialMenu": &state.SpecialMenuStateInput{RenderDef: gRender, UIRenderer: ui_render.NewUIRenderer(gRender), Menu: ui.NewMenu(2)},
"inventory":   inventoryStateInput,
}
gReady = true
writeLog("6. ENGINE READY!")
}

//export NativeStep
func NativeStep() {
if !gReady {
return
}
defer func() {
if r := recover(); r != nil {
writeLog(fmt.Sprintf("PANIC in NativeStep: %v", r))
gReady = false
}
}()
gWindow.StartFrame()
var err error
switch gState.GameState {
case state.GAME_STATE_MAIN_MENU:
err = state.HandleMainMenu(gInputs["mainMenu"].(*state.MainMenuStateInput), gState, gWindow)
case state.GAME_STATE_MAIN_GAME:
err = state.HandleMainGame(gInputs["mainGame"].(*state.MainGameStateInput), gState, gWindow)
case state.GAME_STATE_INVENTORY:
state.HandleInventory(gInputs["inventory"].(*state.InventoryStateInput), gState, gWindow)
case state.GAME_STATE_LOAD_SAVE:
err = state.HandleLoadSave(gRender, gState, gWindow)
case state.GAME_STATE_SPECIAL_MENU:
err = state.HandleSpecialMenu(gInputs["specialMenu"].(*state.SpecialMenuStateInput), gState, gWindow)
}
if err != nil {
writeLog("Frame error: " + err.Error())
gReady = false
}
}

//export NativeTouch
func NativeTouch(x, y C.float, down C.int) {
if gWindow != nil && gWindow.InputHandler != nil {
gWindow.InputHandler.ProcessTouch(float32(x), float32(y), down != 0)
}
}

func main() {}
