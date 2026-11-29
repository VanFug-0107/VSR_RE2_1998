package org.libsdl.app;

import android.app.Activity;
import android.graphics.Color;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.Gravity;
import android.view.MotionEvent;
import android.widget.Button;
import android.widget.FrameLayout;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class GameActivity extends Activity {
    static {
        System.loadLibrary("main");
    }

    public static native void NativeInit(int width, int height);
    public static native void NativeStep();
    public static native void NativeTouch(float x, float y, int down);

    private GLSurfaceView glView;
    private boolean initialized = false;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        FrameLayout root = new FrameLayout(this);

        glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(3);
        glView.setRenderer(new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl, EGLConfig config) {}

            @Override
            public void onSurfaceChanged(GL10 gl, int width, int height) {
                if (!initialized) {
                    initialized = true;
                    NativeInit(width, height);
                }
            }

            @Override
            public void onDrawFrame(GL10 gl) {
                NativeStep();
            }
        });
        glView.setOnTouchListener((v, event) -> {
            float nx = event.getX() / v.getWidth();
            float ny = event.getY() / v.getHeight();
            int action = event.getActionMasked();
            int down = (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_MOVE) ? 1 : 0;
            NativeTouch(nx, ny, down);
            return true;
        });
        root.addView(glView);

        Button exitBtn = new Button(this);
        exitBtn.setText("EXIT");
        exitBtn.setTextSize(11);
        exitBtn.setTextColor(Color.WHITE);
        exitBtn.setBackgroundColor(Color.argb(140, 180, 0, 0));
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(150, 75, Gravity.TOP | Gravity.END);
        lp.setMargins(0, 16, 16, 0);
        exitBtn.setLayoutParams(lp);
        exitBtn.setOnClickListener(v -> finishAffinity());
        root.addView(exitBtn);

        setContentView(root);
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (glView != null) glView.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (glView != null) glView.onResume();
    }
}
