package client

import (
    "github.com/go-gl/mathgl/mgl64"
    "github.com/veandco/go-sdl2/sdl"
)

type Action int

const (
    ACTION_BUTTON Action = iota
    MENU_UP_BUTTON
    MENU_DOWN_BUTTON
    MENU_LEFT_BUTTON
    MENU_RIGHT_BUTTON
    PLAYER_FORWARD
    PLAYER_BACKWARD
    PLAYER_ROTATE_LEFT
    PLAYER_ROTATE_RIGHT
    PLAYER_VIEW_INVENTORY
    DEBUG_DUMP
    PROGRAM_QUIT
    ACTION_COUNT
)

type InputHandler struct {
    actionActions     [ACTION_COUNT]bool
    activeActionsLast [ACTION_COUNT]bool
    cursorChange      mgl64.Vec2
}

func NewInputHandler() *InputHandler {
    return &InputHandler{}
}

func (h *InputHandler) IsActive(a Action) bool {
    return h.actionActions[a]
}

func (h *InputHandler) IsActiveOnce(a Action) bool {
    return h.actionActions[a] && !h.activeActionsLast[a]
}

func (h *InputHandler) snapshotKeyState() {
    h.activeActionsLast = h.actionActions
}

func (h *InputHandler) processTouch(x, y float32, down bool) {
    if x < 0.45 {
        if !down {
            h.actionActions[PLAYER_FORWARD] = false
            h.actionActions[PLAYER_BACKWARD] = false
            h.actionActions[PLAYER_ROTATE_LEFT] = false
            h.actionActions[PLAYER_ROTATE_RIGHT] = false
            h.actionActions[MENU_UP_BUTTON] = false
            h.actionActions[MENU_DOWN_BUTTON] = false
            h.actionActions[MENU_LEFT_BUTTON] = false
            h.actionActions[MENU_RIGHT_BUTTON] = false
            return
        }
        h.actionActions[PLAYER_FORWARD] = y < 0.38
        h.actionActions[MENU_UP_BUTTON] = y < 0.38
        h.actionActions[PLAYER_BACKWARD] = y > 0.62
        h.actionActions[MENU_DOWN_BUTTON] = y > 0.62
        h.actionActions[PLAYER_ROTATE_LEFT] = x < 0.18
        h.actionActions[MENU_LEFT_BUTTON] = x < 0.18
        h.actionActions[PLAYER_ROTATE_RIGHT] = x > 0.27
        h.actionActions[MENU_RIGHT_BUTTON] = x > 0.27
    } else {
        if y < 0.45 {
            h.actionActions[PLAYER_VIEW_INVENTORY] = down
        } else {
            h.actionActions[ACTION_BUTTON] = down
        }
    }
}

func (h *InputHandler) getCursorChange() mgl64.Vec2 { return h.cursorChange }
func (h *InputHandler) updateCursor() {}
