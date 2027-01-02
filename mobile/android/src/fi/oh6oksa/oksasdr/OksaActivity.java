package fi.oh6oksa.oksasdr;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.hardware.input.InputManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.MediaStore;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.view.accessibility.AccessibilityManager;

import androidx.core.content.FileProvider;

import java.io.File;
import java.util.Locale;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

import org.qtproject.qt.android.bindings.QtActivity;

// Qt's activity, with Qt's accessibility bridge only while a screen reader
// explores the screen by touch (TalkBack and the like). Other accessibility
// services (password managers, automation apps, vendor assistants) query the
// screen too, and Qt turns its bridge on for any of them, answering each
// query by blocking Android's UI thread on the Qt thread: with a PTT held
// down that froze the app into "not responding" within seconds on a Lenovo
// tablet (Kurt DL5EAG). Qt reads QT_ANDROID_DISABLE_ACCESSIBILITY when the
// accessibility state changes, so the variable is set before Qt starts and
// then follows touch exploration.
public class OksaActivity extends QtActivity {
    private static final String TAG = "OksaSDR";
    private static final String DISABLE = "QT_ANDROID_DISABLE_ACCESSIBILITY";

    // Roadmap 203: what lies behind Qt's own surface is the app's dark, not
    // the theme's. Qt gives the activity window the theme's windowBackground,
    // and from 6.12.1 it also fills its surface with the theme's splash or
    // background colour before its first frame and at every resize
    // (QtSurface). In the preview of beta 135 the window's edges showed
    // white on both of the user's phones, in dark mode, wherever Qt's
    // surface did not cover them. The window's background is set here, after
    // Qt has set its theme, and the OksaWindow style lays the same colour
    // over that theme: for Qt's own setting of the background, should it come
    // later, and for its fill (Android 12 and later; older ones keep the
    // theme's colour there).
    private void darkWindow() {
        try {
            getWindow().setBackgroundDrawable(new ColorDrawable(0xFF0F1419));
            int style = getResources().getIdentifier("OksaWindow", "style", getPackageName());
            if (style != 0) {
                getTheme().applyStyle(style, true);
            }
        } catch (RuntimeException e) {
            Log.w(TAG, "window background: " + e);
        }
    }

    // Roadmap 597 (a 13 inch tablet, issue 47): the window under the
    // system bars on Android 15 and later, asked for by the app itself.
    // Main.qml asks Qt for the whole screen there (Engine.windowUnderBars).
    // Qt 6.12.1 concludes from the versions alone that Android has laid the
    // window so (QtWindowInsetsController.isEdgeToEdgeEnforced) and no longer
    // asks Android for it. But the enforcement is a switch of the system's
    // (PhoneWindow.isEdgeToEdgeEnforced: a build flag and a compatibility
    // change). A system with it off lays the window between the bars, Qt
    // draws for the whole screen into that lower surface, and OpenGL counts
    // from the bottom: the picture sits both bars' heights too high, its top
    // rows are gone, and a touch lands on what is drawn that much higher.
    // Where Android enforces it, setDecorFitsSystemWindows does nothing
    // (PhoneWindow returns at once), and the bars' colours are left alone:
    // the window's status bar colour is always transparent there.
    private static String windowState = "";
    private boolean askedUnderBars = false;

    @SuppressWarnings("deprecation")
    private void windowUnderBars() {
        if (Build.VERSION.SDK_INT < 35) {
            return;
        }
        try {
            Window window = getWindow();
            window.getDecorView();
            int bar = window.getStatusBarColor();
            window.setDecorFitsSystemWindows(false);
            if (bar != Color.TRANSPARENT) {
                askedUnderBars = true;
                window.setStatusBarColor(Color.TRANSPARENT);
                window.setNavigationBarColor(Color.TRANSPARENT);
            }
            pageUnderTitleBar(window);
            windowState = bar == Color.TRANSPARENT
                ? "laid under the bars by Android"
                : String.format(Locale.ROOT, "not laid under the bars by Android (status bar #%08x), asked for by the app", bar);
        } catch (RuntimeException e) {
            windowState = "under the bars: " + e;
            Log.w(TAG, "window " + windowState);
        }
    }

    // Roadmap 611 (a phone's desktop mode on an external screen, issue 54):
    // the same fault from a window's title bar. Android lays the view below
    // the title bar it draws (DecorView.updateColorViews consumes the caption
    // bar's inset, whatever setDecorFitsSystemWindows says) unless the app
    // tells that its own page fills that strip too. Qt gives an expanded
    // window the whole window's size, the title bar included, at the start
    // and at every resize (QPlatformScreen::resizeMaximizedWindows), so the
    // picture sat the title bar's height too high. Told so, Android lays the
    // view over the whole window and the title bar's height comes to Qt as a
    // safe area, as a status bar's does. A window without a title bar (every
    // full screen one) is laid as before.
    private static void pageUnderTitleBar(Window window) {
        WindowInsetsController bars = window.getInsetsController();
        if (bars == null) {
            return;
        }
        final int clear = WindowInsetsController.APPEARANCE_TRANSPARENT_CAPTION_BAR_BACKGROUND;
        bars.setSystemBarsAppearance(clear, clear);
        // The title bar's text and buttons then stand on the page's own
        // colour: dark on a light page, as the status bar's, which Qt sets by
        // the page's look (and sets again when the look is changed). Asked
        // only when Android lays the window out or draws its views; Qt's own
        // frames go past this.
        window.getDecorView().getViewTreeObserver().addOnPreDrawListener(() -> {
            WindowInsetsController now = window.getInsetsController();
            if (now != null) {
                final int look = now.getSystemBarsAppearance();
                final int dark = WindowInsetsController.APPEARANCE_LIGHT_CAPTION_BARS;
                final int want = (look & WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS) != 0 ? dark : 0;
                if ((look & dark) != want) {
                    now.setSystemBarsAppearance(want, dark);
                }
            }
            return true;
        });
    }

    // The same for a camera cutout on the screen's long side: Android that
    // enforces the layout takes every mode for ALWAYS, Qt asks for the short
    // sides only. Set here because Qt sets its own after the start.
    @Override
    public void onWindowAttributesChanged(WindowManager.LayoutParams params) {
        if (askedUnderBars) {
            params.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        }
        super.onWindowAttributesChanged(params);
    }

    // Where Android has laid Qt's view, next to Main.qml's own "window:" line
    // in the log: the two must tell the same size, or the picture is out of
    // its place. Looked at only when a layout has moved or resized the view,
    // once it has settled; Qt itself moves it at the start.
    private String placeNoted = "";
    private final Runnable placeNote = () -> {
        View view = qtView();
        if (view == null || !keyLogOn) {
            return;
        }
        View decor = getWindow().getDecorView();
        int[] at = new int[2];
        view.getLocationInWindow(at);
        String place = view.getWidth() + "x" + view.getHeight() + " px at " + at[0] + "," + at[1] + " of "
            + decor.getWidth() + "x" + decor.getHeight();
        if (!place.equals(placeNoted)) {
            placeNoted = place;
            note("window: Android laid it " + place + (windowState.isEmpty() ? "" : "; " + windowState));
        }
    };

    private View qtView() {
        ViewGroup content = findViewById(android.R.id.content);
        return content != null ? content.getChildAt(0) : null;
    }

    private void notePlace() {
        View decor = getWindow().getDecorView();
        decor.removeCallbacks(placeNote);
        decor.postDelayed(placeNote, 1500);
    }

    private void watchPlace() {
        View view = qtView();
        if (view != null) {
            view.addOnLayoutChangeListener((v, l, t, r, b, oldL, oldT, oldR, oldB) -> {
                if (l != oldL || t != oldT || r != oldR || b != oldB) {
                    notePlace();
                }
            });
        }
    }

    @Override
    public void onCreate(Bundle savedInstanceState) {
        AccessibilityManager manager =
            (AccessibilityManager) getSystemService(Context.ACCESSIBILITY_SERVICE);
        if (manager != null) {
            follow(manager.isTouchExplorationEnabled());
            // A screen reader turned on while the app runs: Qt picks it up
            // with the next accessibility change, or at the latest on the
            // next start.
            manager.addTouchExplorationStateChangeListener(OksaActivity::follow);
        }
        super.onCreate(savedInstanceState);
        darkWindow();
        windowUnderBars();
        watchPlace();
        current = this;
        InputManager input = (InputManager) getSystemService(Context.INPUT_SERVICE);
        if (input != null) {
            input.registerInputDeviceListener(dialWatch, null);
        }
        IntentFilter ptt = new IntentFilter();
        for (String action : PTT_ACTIONS) {
            ptt.addAction(action);
        }
        try {
            if (Build.VERSION.SDK_INT >= 33) {
                registerReceiver(pttWatch, ptt, Context.RECEIVER_EXPORTED);
            } else {
                registerReceiver(pttWatch, ptt);
            }
            pttState = "listening for " + PTT_ACTIONS.length + " push-to-talk broadcasts";
        } catch (RuntimeException e) {
            pttState = "push-to-talk broadcasts not listened for: " + e;
        }
    }

    @Override
    protected void onDestroy() {
        InputManager input = (InputManager) getSystemService(Context.INPUT_SERVICE);
        if (input != null) {
            input.unregisterInputDeviceListener(dialWatch);
        }
        try {
            unregisterReceiver(pttWatch);
        } catch (IllegalArgumentException e) {
            // never registered
        }
        if (current == this) {
            current = null;
        }
        super.onDestroy();
    }

    // A file to open from any provider (roadmap 129): Android's own picker.
    // Qt 6.12's QML FileDialog keeps only the phone's own storage's files
    // (its content: URLs count as local), so a Google Drive, OneDrive,
    // Dropbox or Nextcloud file chosen there was dropped. The URL goes back
    // to C++ as it is; read, write and a lasting grant are offered, so the
    // shared ADIF file can take its grant as before.
    private static final int PICK_DOCUMENT = 0x129;
    private static volatile OksaActivity current;
    private static int pickPurpose = 0;
    private static native void documentPicked(int purpose, String uri);

    public static boolean pickDocument(int purpose) {
        final OksaActivity activity = current;
        if (activity == null) {
            return false;
        }
        activity.runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            // Purpose 5 is an SSTV slot's picture, 7 the display's background
            // (roadmap 163): MobileEnginePicker.cpp's kPurposes.
            intent.setType(purpose == 5 || purpose == 7 ? "image/*" : "*/*");
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION
                            | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            pickPurpose = purpose;
            try {
                activity.startActivityForResult(intent, PICK_DOCUMENT);
            } catch (RuntimeException e) {
                Log.w(TAG, "file picker: " + e);
                picked(purpose, "");
            }
        });
        return true;
    }

    // Roadmap 327: a picture from the phone's own camera app for an SSTV
    // Send slot. The camera app writes it to a file of the app's own, handed
    // over through the FileProvider Qt declares (files-path); C++ has asked
    // for the CAMERA permission first. The file's path, or "" when the
    // picture was not taken, goes back to C++ (PhotoPicker.cpp).
    private static final int TAKE_PHOTO = 0x12A;
    private static volatile File photoFile;
    private static native void photoTaken(String path);

    public static boolean hasCamera() {
        final OksaActivity activity = current;
        return activity != null && activity.getPackageManager().hasSystemFeature(PackageManager.FEATURE_CAMERA_ANY);
    }

    public static boolean takePhoto() {
        final OksaActivity activity = current;
        if (activity == null) {
            return false;
        }
        activity.runOnUiThread(() -> {
            try {
                File file = new File(activity.getFilesDir(), "sstv-camera.jpg");
                file.delete();
                Uri uri = FileProvider.getUriForFile(activity, activity.getPackageName() + ".qtprovider", file);
                Intent intent = new Intent(MediaStore.ACTION_IMAGE_CAPTURE);
                intent.putExtra(MediaStore.EXTRA_OUTPUT, uri);
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
                photoFile = file;
                activity.startActivityForResult(intent, TAKE_PHOTO);
            } catch (RuntimeException e) {
                Log.w(TAG, "camera: " + e);
                photoFile = null;
                taken("");
            }
        });
        return true;
    }

    private static void taken(String path) {
        try {
            photoTaken(path);
        } catch (UnsatisfiedLinkError e) {
            Log.w(TAG, "camera: no bridge to C++: " + e);
        }
    }

    private static void picked(int purpose, String uri) {
        try {
            documentPicked(purpose, uri);
        } catch (UnsatisfiedLinkError e) {
            Log.w(TAG, "file picker: no bridge to C++: " + e);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == PICK_DOCUMENT) {
            Uri uri = resultCode == RESULT_OK && data != null ? data.getData() : null;
            picked(pickPurpose, uri != null ? uri.toString() : "");
            return;
        }
        if (requestCode == TAKE_PHOTO) {
            File file = photoFile;
            photoFile = null;
            taken(resultCode == RESULT_OK && file != null && file.length() > 0 ? file.getAbsolutePath() : "");
            return;
        }
        super.onActivityResult(requestCode, resultCode, data);
    }

    // A Ulanzi Dial (D100H, roadmap 83): a Bluetooth keyboard whose knob
    // sends the volume keys, its press Mute, the top keys the media keys
    // and the side keys Ctrl+V / C / Y / Z. While the app has it on (set
    // from C++ once its native ulanziKey is registered), the dial's own keys
    // go there as Linux key codes and nowhere else, so its knob does not
    // change the volume; the phone's own buttons, a headset and other
    // keyboards keep theirs (told apart by the dial's vendor and product).
    private static volatile boolean ulanziOn = false;
    private static final Set<Integer> dialIds = ConcurrentHashMap.newKeySet();
    private static native void ulanziKey(int linuxKey, int value);

    public static void setUlanziOn(boolean on) {
        ulanziOn = on;
    }

    // The dial's name when one is connected, else "".
    public static String ulanziDevice() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (isDial(device)) {
                return device.getName();
            }
        }
        return "";
    }

    private static boolean isDial(InputDevice device) {
        if (device == null) {
            return false;
        }
        if (device.getVendorId() == 0xFFF1 && device.getProductId() == 0x0082) {
            return true;
        }
        String name = device.getName();
        return name != null && name.startsWith("Ulanzi");
    }

    // The Linux code the desktop's decoder takes (KEY_VOLUMEUP 115 ...).
    private static int linuxCode(KeyEvent event) {
        switch (event.getKeyCode()) {
            case KeyEvent.KEYCODE_VOLUME_UP: return 115;
            case KeyEvent.KEYCODE_VOLUME_DOWN: return 114;
            case KeyEvent.KEYCODE_VOLUME_MUTE:
            case KeyEvent.KEYCODE_MUTE: return 113;
            case KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE:
            case KeyEvent.KEYCODE_MEDIA_PLAY:
            case KeyEvent.KEYCODE_MEDIA_PAUSE: return 164;
            case KeyEvent.KEYCODE_MEDIA_PREVIOUS: return 165;
            case KeyEvent.KEYCODE_MEDIA_NEXT: return 163;
            case KeyEvent.KEYCODE_CTRL_LEFT: return 29;
            case KeyEvent.KEYCODE_CTRL_RIGHT: return 97;
            case KeyEvent.KEYCODE_V: return 47;
            case KeyEvent.KEYCODE_C: return 46;
            case KeyEvent.KEYCODE_Y: return 21;
            case KeyEvent.KEYCODE_Z: return 44;
            default: return event.getScanCode();
        }
    }

    // The CW keyboard paddles' side keys (roadmap 354, Hal Reid's Galaxy S25
    // FE with a Vail paddle adapter): Qt 6.12's Android plugin hands key
    // events on with no scan code, so left and right Ctrl (and Alt) reached
    // the app as one key and the right one keyed dits. Their Android key
    // codes go to the engine as well (0 left Ctrl, 1 right Ctrl, 2 left Alt,
    // 3 right Alt: SideKeys.h's order); the event still goes on to Qt. On
    // from C++ once its native sideKey is registered (SideKeys.cpp).
    private static volatile boolean sideKeysOn = false;
    private static native void sideKey(int key, boolean pressed);

    public static void setSideKeysOn(boolean on) {
        sideKeysOn = on;
    }

    private static int sideKeyOf(int keyCode) {
        switch (keyCode) {
            case KeyEvent.KEYCODE_CTRL_LEFT: return 0;
            case KeyEvent.KEYCODE_CTRL_RIGHT: return 1;
            case KeyEvent.KEYCODE_ALT_LEFT: return 2;
            case KeyEvent.KEYCODE_ALT_RIGHT: return 3;
            default: return -1;
        }
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (ulanziOn) {
            InputDevice device = event.getDevice();
            if (isDial(device)) {
                dialIds.add(device.getId());
                int action = event.getAction();
                if (action == KeyEvent.ACTION_DOWN || action == KeyEvent.ACTION_UP) {
                    int code = linuxCode(event);
                    if (code > 0) {
                        int value = action == KeyEvent.ACTION_UP ? 0 : event.getRepeatCount() > 0 ? 2 : 1;
                        ulanziKey(code, value);
                    }
                }
                return true;
            }
        }
        if (sideKeysOn) {
            int side = sideKeyOf(event.getKeyCode());
            int action = event.getAction();
            if (side >= 0 && event.getRepeatCount() == 0
                    && (action == KeyEvent.ACTION_DOWN || action == KeyEvent.ACTION_UP)) {
                sideKey(side, action == KeyEvent.ACTION_DOWN);
            }
        }
        logKey(event);
        return super.dispatchKeyEvent(event);
    }

    // The key log (roadmap 119, Rob Metallo VA3MET's UNIWA F400, whose side
    // PTT key works with Zello and other push-to-talk apps): a handset's PTT
    // key reaches apps as a key (often a vendor code, or one Android cannot
    // name, with its scan code) or as a broadcast push-to-talk apps listen
    // for. Both are written to the app's log, so one press and Log > Send to
    // the developer tell which; nothing is keyed by them in this step. A full
    // keyboard's typing keys are the app's own (Space PTT, the arrows, the
    // F-keys) and are not logged; every other key is, from any device (the
    // handset's buttons, a remote, a Bluetooth PTT button).
    private static volatile boolean keyLogOn = false;
    private static native void keyLog(String line);
    private static final int KEY_LINES_MAX = 40;
    private static int keyLines = 0;
    private static String pttState = "push-to-talk broadcasts not listened for";

    // Zello's, which handset makers send for it (support.zello.com, hardware
    // partner integration), and the handsets' own in public documents:
    // RugGear's and other MediaTek handsets', Sonim's, Zebra's.
    private static final String[] PTT_ACTIONS = {
        "com.zello.ptt.down", "com.zello.ptt.up",
        "com.zello.intent.buttonExtra1.down", "com.zello.intent.buttonExtra1.up",
        "android.intent.action.PTT.down", "android.intent.action.PTT.up",
        "com.sonim.intent.action.PTT_KEY_DOWN", "com.sonim.intent.action.PTT_KEY_UP",
        "com.symbol.button.L2",
    };

    // From C++ once its native keyLog is registered (android/KeyLog.cpp).
    public static void setKeyLogOn(boolean on) {
        keyLogOn = on;
        if (on) {
            note("key log: on (every key but a keyboard's typing keys); " + pttState);
            final OksaActivity activity = current;
            if (activity != null) {
                activity.runOnUiThread(activity::notePlace);
            }
        }
    }

    private static void note(String line) {
        if (keyLogOn) {
            try {
                keyLog(line);
                return;
            } catch (UnsatisfiedLinkError e) {
                keyLogOn = false;
            }
        }
        Log.i(TAG, line);
    }

    // The first lines of a run only: a held or chattering key fills no log.
    private static boolean takeLine() {
        if (keyLines < KEY_LINES_MAX) {
            ++keyLines;
            return true;
        }
        if (keyLines == KEY_LINES_MAX) {
            ++keyLines;
            note("key log: " + KEY_LINES_MAX + " lines, no more in this run");
        }
        return false;
    }

    private static String describe(InputDevice device) {
        if (device == null) {
            return "no device";
        }
        String where = Build.VERSION.SDK_INT >= 29 ? (device.isExternal() ? " external" : " built-in") : "";
        return String.format(Locale.ROOT, "\"%s\" %04x:%04x%s", device.getName(), device.getVendorId(),
                             device.getProductId(), where);
    }

    // A full keyboard's typing keys (letters, digits, punctuation, Space,
    // Tab, Enter, the arrows and editing keys, modifiers, F1-F12, Esc): the
    // app's own or typed text, never logged. Anything else from a keyboard
    // is: the volume, media, camera and headset keys and vendor codes, as a
    // handset may report its buttons, the PTT key among them, as a full
    // keyboard (the emulator's hardware keys come so).
    private static boolean typingKey(int code) {
        if ((code >= KeyEvent.KEYCODE_0 && code <= KeyEvent.KEYCODE_9)
            || (code >= KeyEvent.KEYCODE_A && code <= KeyEvent.KEYCODE_Z)
            || (code >= KeyEvent.KEYCODE_F1 && code <= KeyEvent.KEYCODE_F12)
            || (code >= KeyEvent.KEYCODE_NUMPAD_0 && code <= KeyEvent.KEYCODE_NUMPAD_RIGHT_PAREN)
            || (code >= KeyEvent.KEYCODE_DPAD_UP && code <= KeyEvent.KEYCODE_DPAD_CENTER)
            || (code >= KeyEvent.KEYCODE_COMMA && code <= KeyEvent.KEYCODE_SPACE)
            || (code >= KeyEvent.KEYCODE_ENTER && code <= KeyEvent.KEYCODE_AT)
            || (code >= KeyEvent.KEYCODE_ESCAPE && code <= KeyEvent.KEYCODE_INSERT)) {
            return true;
        }
        switch (code) {
            case KeyEvent.KEYCODE_STAR:
            case KeyEvent.KEYCODE_POUND:
            case KeyEvent.KEYCODE_PLUS:
            case KeyEvent.KEYCODE_PAGE_UP:
            case KeyEvent.KEYCODE_PAGE_DOWN:
            case KeyEvent.KEYCODE_NUM_LOCK:
                return true;
            default:
                return false;
        }
    }

    private static void logKey(KeyEvent event) {
        int action = event.getAction();
        if ((action != KeyEvent.ACTION_DOWN && action != KeyEvent.ACTION_UP) || event.getRepeatCount() > 0) {
            return;
        }
        InputDevice device = event.getDevice();
        int code = event.getKeyCode();
        boolean keyboard = device != null && device.getKeyboardType() == InputDevice.KEYBOARD_TYPE_ALPHABETIC;
        if (keyboard && typingKey(code)) {
            return;
        }
        if (!takeLine()) {
            return;
        }
        note(String.format(Locale.ROOT, "key %s: %s (%d) scan %d from %s",
                           action == KeyEvent.ACTION_DOWN ? "down" : "up", KeyEvent.keyCodeToString(code), code,
                           event.getScanCode(), describe(device)));
    }

    private final BroadcastReceiver pttWatch = new BroadcastReceiver() {
        // Bundle.get: the extras' types are the sender's, unknown here.
        @SuppressWarnings("deprecation")
        @Override
        public void onReceive(Context context, Intent intent) {
            if (!takeLine()) {
                return;
            }
            StringBuilder line = new StringBuilder("ptt broadcast: ").append(intent.getAction());
            Bundle extras = intent.getExtras();
            if (extras != null) {
                for (String key : extras.keySet()) {
                    line.append(' ').append(key).append('=').append(String.valueOf(extras.get(key)));
                    if (line.length() > 300) {
                        line.append(" ...");
                        break;
                    }
                }
            }
            note(line.toString());
        }
    };

    // The dial gone (off, out of range): what it held is let go.
    private final InputManager.InputDeviceListener dialWatch = new InputManager.InputDeviceListener() {
        @Override
        public void onInputDeviceAdded(int id) {
        }

        @Override
        public void onInputDeviceChanged(int id) {
        }

        @Override
        public void onInputDeviceRemoved(int id) {
            if (dialIds.remove(id) && ulanziOn) {
                ulanziKey(-1, 0);
            }
        }
    };

    // Android's own view of the activity, in Qt's application states:
    // 4 resumed (Active), 2 started (Inactive, on screen), 0 stopped
    // (Suspended). Qt's state can end up Suspended with the app on screen
    // (beta 40 and 41: Active and then the Suspended of the earlier stop,
    // and the waterfall stayed paused); androidStartup's check sets it right
    // from this. Counted, so that a new instance's start before an old one's
    // stop still reads as on screen.
    private static int started = 0;
    private static int resumed = 0;

    // AlertReceiver: an alert then shows in the app itself.
    static boolean inFront() {
        return resumed > 0;
    }
    private static volatile int lifecycle = 0;

    public static int lifecycleState() {
        return lifecycle;
    }

    private static void update() {
        lifecycle = resumed > 0 ? 4 : started > 0 ? 2 : 0;
    }

    @Override
    protected void onStart() {
        super.onStart();
        ++started;
        update();
    }

    @Override
    protected void onResume() {
        ++resumed;
        update();
        super.onResume();
    }

    @Override
    protected void onPause() {
        resumed = Math.max(0, resumed - 1);
        update();
        // Away from the screen the dial's keys are the system's, so a held
        // one would never be released here: let go now.
        if (ulanziOn) {
            ulanziKey(-1, 0);
        }
        super.onPause();
    }

    @Override
    protected void onStop() {
        started = Math.max(0, started - 1);
        update();
        super.onStop();
    }

    private static void follow(boolean screenReader) {
        try {
            if (screenReader) {
                Os.unsetenv(DISABLE);
            } else {
                Os.setenv(DISABLE, "1", true);
            }
            Log.i(TAG, "accessibility bridge " + (screenReader ? "on (screen reader)" : "off (no screen reader)"));
        } catch (ErrnoException e) {
            Log.w(TAG, "accessibility bridge: " + e);
        }
    }
}
