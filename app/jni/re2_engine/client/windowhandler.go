package client

import (
"github.com/OpenBiohazard2/OpenBiohazard2/gles"
    "github.com/veandco/go-sdl2/sdl"
)

type WindowHandler struct {
    Window       *sdl.Window
    InputHandler *InputHandler
    shouldClose  bool
    firstFrame   bool
    deltaTime    float64
    lastFrameTime float64
}

func NewWindowHandler(width, height int, title string) *WindowHandler {
    sdl.GLSetAttribute(sdl.GL_CONTEXT_PROFILE_MASK, sdl.GL_CONTEXT_PROFILE_ES)
    sdl.GLSetAttribute(sdl.GL_CONTEXT_MAJOR_VERSION, 3)
    sdl.GLSetAttribute(sdl.GL_CONTEXT_MINOR_VERSION, 0)

    win, err := sdl.CreateWindow(title, sdl.WINDOWPOS_UNDEFINED, sdl.WINDOWPOS_UNDEFINED, int32(width), int32(height), sdl.WINDOW_OPENGL|sdl.WINDOW_FULLSCREEN)
    if err != nil {
        panic(err)
    }
    win.GLCreateContext()
    w, h := win.GetSize()
    gl.Viewport(0, 0, w, h)

    return &WindowHandler{
        Window:       win,
        InputHandler: NewInputHandler(),
        firstFrame:   true,
    }
}

func (w *WindowHandler) StartFrame() {
    w.Window.GLSwap()
    w.InputHandler.snapshotKeyState()

    for event := sdl.PollEvent(); event != nil; event = sdl.PollEvent() {
        switch e := event.(type) {
        case *sdl.QuitEvent:
            w.shouldClose = true
        case *sdl.TouchFingerEvent:
            down := e.Type == sdl.FINGERDOWN || e.Type == sdl.FINGERMOTION
            w.InputHandler.processTouch(e.X, e.Y, down)
        }
    }

    currentTime := float64(sdl.GetTicks()) / 1000.0
    if w.firstFrame {
        w.lastFrameTime = currentTime
        w.firstFrame = false
    }
    w.deltaTime = currentTime - w.lastFrameTime
    w.lastFrameTime = currentTime
}

func (w *WindowHandler) ShouldClose() bool { return w.shouldClose }
func (w *WindowHandler) GetTimeSinceLastFrame() float64 { return w.deltaTime }
func (w *WindowHandler) GetCurrentTime() float64 { return float64(sdl.GetTicks()) / 1000.0 }
