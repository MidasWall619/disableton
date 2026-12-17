package com.disableton.app;

import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

import com.rmsl.juce.JuceActivity;

/** JUCE's activity, plus the built-in game controller as MIDI (disableton/src/AndroidGamepad.cpp). */
public class GamepadActivity extends JuceActivity
{
    private static native boolean gamepadButton (int keyCode, boolean down, boolean repeat);
    private static native void gamepadAxes (float lx, float ly, float rx, float ry, float lt, float rt);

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
