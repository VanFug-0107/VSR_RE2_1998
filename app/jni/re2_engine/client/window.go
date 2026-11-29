package client

import (
	"time"
	"github.com/OpenBiohazard2/OpenBiohazard2/gles"
)

type WindowHandler struct {
	InputHandler  *InputHandler
	shouldClose    bool
	firstFrame     bool
	deltaTime      float64
	lastFrameTime  float64
	startTime      time.Time
}

func NewWindowHandler(width, height int, title string) *WindowHandler {
	gl.Viewport(0, 0, int32(width), int32(height))
	return &WindowHandler{InputHandler: NewInputHandler(), firstFrame: true, startTime: time.Now()}
}

func (w *WindowHandler) StartFrame() {
	w.InputHandler.snapshotKeyState()
	currentTime := time.Since(w.startTime).Seconds()
	if w.firstFrame {
		w.lastFrameTime = currentTime
		w.firstFrame = false
	}
	w.deltaTime = currentTime - w.lastFrameTime
	w.lastFrameTime = currentTime
}

func (w *WindowHandler) ShouldClose() bool { return w.shouldClose }
func (w *WindowHandler) GetTimeSinceLastFrame() float64 { return w.deltaTime }
func (w *WindowHandler) GetCurrentTime() float64 { return time.Since(w.startTime).Seconds() }
