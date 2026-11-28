package main

import (
    "C"
    "fmt"
    "log"
    "os"
    "runtime"

    "github.com/OpenBiohazard2/OpenBiohazard2/client"
    "github.com/OpenBiohazard2/OpenBiohazard2/game"
    "github.com/OpenBiohazard2/OpenBiohazard2/render"
    "github.com/OpenBiohazard2/OpenBiohazard2/resource"
    "github.com/OpenBiohazard2/OpenBiohazard2/state"
    "github.com/OpenBiohazard2/OpenBiohazard2/ui"
    "github.com/OpenBiohazard2/OpenBiohazard2/ui_render"
    "github.com/veandco/go-sdl2/sdl"
)

const (
    WINDOW_WIDTH  = 1280
    WINDOW_HEIGHT = 720
)

//export SDL_main
func SDL_main(argc C.int, argv **C.char) C.int {
    main()
    return 0
}

func main() {
    os.MakedirAll("/sdcard/VSR_RE2_1998/data", 0777)
    if err := resource.ValidateFilesExist(); err != nil {
        log.Println("File validation failed: ", err)
        return
    }

    runtime.LockOSThread()
    if err := sdl.Init(sdl.INIT_VIDEO | sdl.INIT_AUDIO); err != nil {
        panic(err)
    }
    defer sdl.Quit()

    windowHandler := client.NewWindowHandler(WINDOW_WIDTH WINDOW_HEIGHT, "VSR_RE2_1998 by VanFug")

    renderDef, gameDef, gameStateManager := initializeGame()
    defer renderDef.ShaderSystem.Delete()

    stateInputs, err := createStateInputs(renderDef, gameDef)
    if err != nil {
        log.Fatal(err)
    }

    runMainGameLoop(windowHandler, gameStateManager, stateInputs, renderDef)
}

func initializeGame() (*render.RenderDef, *game.GameDef, *state.GameStateManager) {
    renderDef := render.InitRenderer(WINDOW_WIDTH, WINDOW_HEIGHT)
    gameDef := game.NewGame(1, 0, 0)
    gameDef.Player = game.NewPlayer(game.DebugLocations[game.RoomMapKey{StageId: gameDef.StageId, RoomId: gameDef.RoomId}], 180)
    gameStateManager := state.NewGameStateManager()
    return renderDef, gameDef, gameStateManager
}

func createStateInputs(renderDef *render.RenderDef, gameDef *game.GameDef) (map[string]interface{}, error) {
    mainGameStateInput, err := state.NewMainGameStateInput(renderDef, gameDef)
    if err != nil {
        return nil, fmt.Errorf("%w", err)
    }
    inventoryStateInput, err := state.NewInventoryStateInput(renderDef)
    if err != nil {
        return nil, fmt.Errorf("%w", err)
    }
    return map[string]interface{}{
        "mainGame": mainGameStateInput,
        "mainMenu": &state.MainMenuStateInput{RenderDef: renderDef, UIRenderer: ui_render.NewUIRenderer(renderDef), Menu: ui.NewMenu(4)},
        "specialMenu": &state.SpecialMenuStateInput{RenderDef: renderDef, UIRenderer: ui_render.NewUIRenderer(renderDef), Menu: ui.NewMenu(2)},
        "inventory": inventoryStateInput,
    }, nil
}

func runMainGameLoop(windowHandler *client.WindowHandler, gameStateManager *state.GameStateManager, stateInputs map[string]interface{}, renderDef *render.RenderDef) {
    for !windowHandler.ShouldClose() {
        windowHandler.StartFrame()
        var err error
        switch gameStateManager.GameState {
        case state.GAME_STATE_MAIN_MENU:
            err = state.HandleMainMenu(stateInputs["mainMenu"].(*state.MainMenuStateInput), gameStateManager, windowHandler)
        case state.GAME_STATE_MAIN_GAME:
            err = state.HandleMainGame(stateInputs["mainGame"].(*state.MainGameStateInput), gameStateManager, windowHandler)
        case state.GAME_STATE_INVENTORY:
            state.HandleInventory(stateInputs["inventory"].(*state.InventoryStateInput), gameStateManager, windowHandler)
        case state.GAME_STATE_LOAD_SAVE:
            err = state.HandleLoadSave(renderDef, gameStateManager, windowHandler)
        case state.GAME_STATE_SPECIAL_MENU:
            err = state.HandleSpecialMenu(stateInputs["specialMenu"].(*state.SpecialMenuStateInput), gameStateManager, windowHandler)
        }
        if err != nil {
            log.Fatal(err)
        }
    }
}
