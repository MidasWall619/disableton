package com.disableton.app;

import android.app.Presentation;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.widget.FrameLayout;

import com.rmsl.juce.JuceActivity;

/** JUCE's activity, plus the built-in game controller as MIDI (disableton/src/AndroidGamepad.cpp)
    and a second display, such as the AYN Thor's bottom screen (disableton/src/AndroidSecondScreen.cpp). */
public class GamepadActivity extends JuceActivity
{
    private static native boolean gamepadButton (int keyCode, boolean down, boolean repeat);
    private static native void gamepadAxes (float lx, float ly, float rx, float ry, float lt, float rt);
    private static native void secondScreenHost (FrameLayout host);

    private SecondScreen secondScreen;

    /** Hands controller input back to the activity while the second display has focus. */
    private final class SecondScreen extends Presentation
    {
        SecondScreen (Display display) { super (GamepadActivity.this, display); }

        @Override
        public boolean dispatchKeyEvent (KeyEvent event)
        {
            if (fromController (event.getSource()))
                return GamepadActivity.this.dispatchKeyEvent (event);
            return super.dispatchKeyEvent (event);
        }

        @Override
        public boolean dispatchGenericMotionEvent (MotionEvent event)
        {
            if (fromController (event.getSource()))
                return GamepadActivity.this.dispatchGenericMotionEvent (event);
            return super.dispatchGenericMotionEvent (event);
        }
    }

    private final DisplayManager.DisplayListener displayListener = new DisplayManager.DisplayListener()
    {
        @Override public void onDisplayAdded (int id) { showSecondScreen(); }
        @Override public void onDisplayChanged (int id) {}
        @Override public void onDisplayRemoved (int id)
        {
            if (secondScreen != null && secondScreen.getDisplay().getDisplayId() == id)
                hideSecondScreen();
        }
    };

    /** A presentation display if there is one, else any display other than this one's. */
    private Display findSecondDisplay()
    {
        DisplayManager displays = (DisplayManager) getSystemService (Context.DISPLAY_SERVICE);
        Display[] presentation = displays.getDisplays (DisplayManager.DISPLAY_CATEGORY_PRESENTATION);
        if (presentation.length > 0)
            return presentation[0];
        final int ours = getWindowManager().getDefaultDisplay().getDisplayId();
        for (Display display : displays.getDisplays())
            if (display.getDisplayId() != ours)
                return display;
        return null;
    }

    private void showSecondScreen()
    {
        if (secondScreen != null)
            return;
        Display display = findSecondDisplay();
        if (display == null)
            return;
        try
        {
            SecondScreen screen = new SecondScreen (display);
            FrameLayout host = new FrameLayout (screen.getContext());
            screen.setContentView (host);
            screen.show();
            secondScreen = screen;
            secondScreenHost (host);
        }
        catch (RuntimeException e)
        {
            secondScreen = null;  // the display refused a window; stay on one screen
        }
    }

    private void hideSecondScreen()
    {
        if (secondScreen == null)
            return;
        secondScreenHost (null);
        secondScreen.dismiss();
        secondScreen = null;
    }

    @Override
    protected void onCreate (Bundle savedInstanceState)
    {
        super.onCreate (savedInstanceState);
        ((DisplayManager) getSystemService (Context.DISPLAY_SERVICE)).registerDisplayListener (displayListener, null);
    }

    @Override
    protected void onResume()
    {
        super.onResume();
        showSecondScreen();
    }

    @Override
    protected void onDestroy()
    {
        ((DisplayManager) getSystemService (Context.DISPLAY_SERVICE)).unregisterDisplayListener (displayListener);
        hideSecondScreen();
        super.onDestroy();
    }

    private static boolean fromController (int source)
    {
        return (source & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
            || (source & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
            || (source & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD;
    }

    @Override
    public boolean dispatchKeyEvent (KeyEvent event)
    {
        final int action = event.getAction();
        if (fromController (event.getSource())
            && (action == KeyEvent.ACTION_DOWN || action == KeyEvent.ACTION_UP))
        {
            if (gamepadButton (event.getKeyCode(), action == KeyEvent.ACTION_DOWN,
                               event.getRepeatCount() > 0))
                return true;
        }
        return super.dispatchKeyEvent (event);
    }

    @Override
    public boolean dispatchGenericMotionEvent (MotionEvent event)
    {
        if ((event.getSource() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
            && event.getAction() == MotionEvent.ACTION_MOVE)
        {
            gamepadAxes (event.getAxisValue (MotionEvent.AXIS_X),
                         event.getAxisValue (MotionEvent.AXIS_Y),
                         event.getAxisValue (MotionEvent.AXIS_Z),
                         event.getAxisValue (MotionEvent.AXIS_RZ),
                         Math.max (event.getAxisValue (MotionEvent.AXIS_LTRIGGER),
                                   event.getAxisValue (MotionEvent.AXIS_BRAKE)),
                         Math.max (event.getAxisValue (MotionEvent.AXIS_RTRIGGER),
                                   event.getAxisValue (MotionEvent.AXIS_GAS)));
            return true;
        }
        return super.dispatchGenericMotionEvent (event);
    }
}
