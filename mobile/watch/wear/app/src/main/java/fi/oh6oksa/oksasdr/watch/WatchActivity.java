package fi.oh6oksa.oksasdr.watch;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Typeface;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.text.SpannableString;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.text.style.UnderlineSpan;
import android.util.Log;
import android.util.TypedValue;
import android.view.Display;
import android.view.Gravity;
import android.view.HapticFeedbackConstants;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.GridLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.window.OnBackInvokedCallback;
import android.window.OnBackInvokedDispatcher;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.Locale;

/**
 * OksaSDR on a Wear OS watch (roadmap 531): a remote control of the OksaSDR
 * that runs on the phone. The frequency, turned with the crown or the bezel (a
 * tap on it moves the step to the next digit), the band, the mode, the S
 * meter, mute, and PTT when the phone's Setup allows it: Hold to talk
 * transmits while a finger is on it, Tap on / off from one tap to the next one
 * anywhere on the watch (Talk). Either way only while this page is in front;
 * that the radio is on the air is shown by the radio's word, never by the
 * finger. An over tapped on keeps the screen lit, and goes on when the wrist
 * or a palm dims it all the same: the page is in front then and the watch's
 * app runs. It ends when another app or the watch face comes in front, and
 * when the screen goes dark.
 *
 * The phone sends its state only while this page is in view: the watch says
 * every two seconds that it is (PhoneLink), so nothing costs while unused.
 */
public class WatchActivity extends Activity implements PhoneLink.Listener, PttArea.Hold {
    static final int RED = Color.rgb(211, 54, 54);
    private static final int BG = Color.rgb(15, 20, 25);
    private static final int BUTTON = Color.rgb(45, 57, 72);
    private static final int ACCENT = Color.rgb(27, 111, 202);
    private static final int BLUE = Color.rgb(63, 182, 255);
    private static final int DIM = Color.rgb(139, 150, 163);
    private static final int AMBER = Color.rgb(255, 193, 84);
    private static final int DARK_RED = Color.rgb(96, 32, 34);
    private static final long[] STEPS = {10, 100, 1000, 10000};
    private static final long NOTE_MS = 6000;

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final VoiceSender voice = new VoiceSender();
    private PhoneLink link;
    private Talk talk;
    private MeterRing ring;
    private FrameLayout root, main;
    private View chooser;
    private Object back;        // the list's own Back (OnBackInvokedCallback, Android 13 on)
    private TextView reading, frequency, advice, help;
    private Button band, mode, mute;
    private PttArea ptt;

    private JSONObject state = new JSONObject();
    private Boolean withPtt;    // the page as it is laid out now
    private long shownHz;       // what the page shows: the phone's, or ahead of it while the crown turns
    private long stepHz = 100;
    private float turn;         // the crown's part of a step
    private long lastTurnAt, stepShownAt, onAirSince, noteAt;
    private int unsentSteps;
    private boolean asked;      // for Bluetooth: once by itself, then by a tap
    private boolean quiet, wasOnAir, tone;
    private boolean front, live;    // the page is in front; and the screen is on: the link is open
    private boolean resting;        // the screen dimmed, or just on again and nothing heard yet
    private boolean dim;            // the screen dimmed while an over tapped on goes on
    private boolean ending;         // this touch has ended an over: nothing else comes of it
    private PowerManager.WakeLock awake;
    private Ear ear;                // the radio's sound from this watch, when Setup on the phone says so
    private PowerManager.WakeLock hearing;
    private long darkSince;
    private int left = -1;          // seconds before the time limit, when it is near
    private String note = "";   // the watch's own words in the PTT area
    private volatile long voiceOver = -1;

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        root = new FrameLayout(this);
        root.setBackgroundColor(BG);
        ring = new MeterRing(this);
        root.addView(ring, match());
        main = mainPage();
        root.addView(main, match());
        setContentView(root);
        link = new PhoneLink(this, this);
        talk = new Talk(link::ptt);
        ear = new Ear(this);
        hearing = getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "OksaSDR:sound");
        hearing.setReferenceCounted(false);
        awake = getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "OksaSDR:over");
        awake.setReferenceCounted(false);
        if (getIntent().getBooleanExtra("demo", false)) {
            link.demo(getIntent().getStringExtra("show"));   // pictures and trials without a phone
        } else if (BuildConfig.DEBUG && getIntent().getIntExtra("test", 0) > 0) {
            link.test(getIntent().getIntExtra("test", 0));
            tone = getIntent().getBooleanExtra("tone", false);
        }
        showState();
    }

    @Override
    protected void onResume() {
        super.onResume();
        root.requestFocus();
        front = true;
        getSystemService(DisplayManager.class).registerDisplayListener(screen, handler);
        follow();
    }

    @Override
    protected void onPause() {
        front = false;
        getSystemService(DisplayManager.class).unregisterDisplayListener(screen);
        follow();
        super.onPause();
    }

    // The wrist turned away or a palm on the glass dims the screen, and on
    // Wear OS 5 and newer the page stays in front then: no onPause.
    private final DisplayManager.DisplayListener screen = new DisplayManager.DisplayListener() {
        @Override
        public void onDisplayAdded(int id) {
        }

        @Override
        public void onDisplayRemoved(int id) {
        }

        @Override
        public void onDisplayChanged(int id) {
            follow();
        }
    };

    private boolean screenOn() {
        // This one knows some hundred ms before the display's own state.
        if (!getSystemService(PowerManager.class).isInteractive()) {
            return false;
        }
        final Display d = getSystemService(DisplayManager.class).getDisplay(Display.DEFAULT_DISPLAY);
        return d == null || d.getState() == Display.STATE_ON || d.getState() == Display.STATE_UNKNOWN;
    }

    // Dark altogether: on its way from lit to dimmed the screen may be it for a moment.
    private boolean dark(boolean on) {
        final Display d = on ? null : getSystemService(DisplayManager.class).getDisplay(Display.DEFAULT_DISPLAY);
        if (d == null || d.getState() != Display.STATE_OFF) {
            darkSince = 0;
            return false;
        }
        darkSince = darkSince > 0 ? darkSince : SystemClock.elapsedRealtime();
        return SystemClock.elapsedRealtime() - darkSince > 700;
    }

    // Behind another app nothing goes on transmitting, and with the screen
    // dimmed only an over tapped on: On air has to be seen. Otherwise the link
    // rests: it would keep the watch awake.
    private void follow() {
        final boolean on = screenOn(), now = front && (on || (talk.locked() || ear.on() && !talk.held()) && !dark(on));
        if (dim != (now && !on)) {
            dim = now && !on;
            Log.i("OksaWatch", dim ? talk.locked() ? "dimmed, the over goes on" : "dimmed, the sound goes on" : "not dimmed");
            showState();
        }
        if (now == live) {
            return;
        }
        live = now;
        Log.i("OksaWatch", now ? "awake" : "at rest");
        if (!now) {
            ptt.letGo();
            if (talk.held()) {
                up();
            }
            hear();
            link.stop();
            talk.linkGone(SystemClock.elapsedRealtime());
            quiet = false;
            resting = state.has("hz");
        } else if (link.allowed()) {
            noteAt = SystemClock.elapsedRealtime();     // why an over ended in the dark is still to be read
            link.start();
            handler.postDelayed(this::heardNothing, 3000);
        } else if (!asked) {
            asked = true;
            askBluetooth();
        }
        showState();
    }

    // The speaker as the phone's Setup wants it: on in view, silent while transmitting.
    private void hear() {
        final boolean on = live && !quiet && state.optBoolean("ear");
        if (on != ear.on()) {
            handler.removeCallbacks(says);
            if (on) {
                hearing.acquire();
                ear.start();
                handler.post(says);
            } else {
                ear.stop();
                hearing.release();
            }
            Log.i("OksaWatch", on ? "the sound on the watch" : "the sound not on the watch");
            follow();
        }
        ear.silent(talk.held() || state.optBoolean("tx"));
    }

    private final Runnable says = new Runnable() {
        @Override
        public void run() {
            follow();               // the screen may have gone dark without a word
            final long came = ear.playing();
            if (came > 0 && !talk.held()) {
                link.ear(came);
            }
            if (ear.on()) {
                handler.postDelayed(this, 300);
            }
        }
    };

    @Override
    public void onSound(long k, byte[] piece) {
        ear.take(k, piece);
    }

    private void heardNothing() {
        if (live && resting) {
            resting = false;
            state = new JSONObject();
            showState();
        }
    }

    @Override
    public void onWindowFocusChanged(boolean has) {
        super.onWindowFocusChanged(has);
        if (!has) {
            ptt.letGo();
            handler.postDelayed(this::covered, 300);
        }
    }

    // Something else has the lit screen: a tap would not reach the over.
    private void covered() {
        if (talk.locked() && !hasWindowFocus() && screenOn()) {
            Log.i("OksaWatch", "covered");
            up();
        }
    }

    private void askBluetooth() {
        if (Build.VERSION.SDK_INT >= 31) {
            requestPermissions(new String[]{Manifest.permission.BLUETOOTH_CONNECT}, 1);
        }
    }

    // --- the page ---------------------------------------------------------

    private static FrameLayout.LayoutParams match() {
        return new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
    }

    /** Everything is a part of the watch's width: the same picture on a small and a large one. */
    private int part(float of) {
        return Math.round(getResources().getDisplayMetrics().widthPixels * of);
    }

    private void place(View v, float left, float top, float width, float height) {
        final FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(part(width), part(height));
        p.leftMargin = part(left);
        p.topMargin = part(top);
        v.setLayoutParams(p);
    }

    private TextView text(float size, int color, boolean bold) {
        final TextView t = new TextView(this);
        t.setTextColor(color);
        t.setTextSize(TypedValue.COMPLEX_UNIT_PX, part(size));
        t.setGravity(Gravity.CENTER);
        t.setIncludeFontPadding(false);
        if (bold) {
            t.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        }
        return t;
    }

    private Button button(String words) {
        final Button b = new Button(this);
        b.setText(words);
        b.setAllCaps(false);
        b.setGravity(Gravity.CENTER);   // the watch theme sets it to the left
        b.setTextColor(Color.WHITE);
        b.setTextSize(TypedValue.COMPLEX_UNIT_PX, part(0.072f));
        b.setMaxLines(1);
        b.setPadding(0, 0, 0, 0);
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setMinHeight(0);
        b.setMinimumHeight(0);
        b.setStateListAnimator(null);
        b.setBackground(Shapes.button(BUTTON, part(0.055f)));
        return b;
    }

    private FrameLayout mainPage() {
        final FrameLayout page = new FrameLayout(this);
        reading = text(0.078f, BLUE, true);
        page.addView(reading);
        frequency = text(0.15f, Color.WHITE, true);
        frequency.setFontFeatureSettings("tnum");
        frequency.setMaxLines(1);
        frequency.setAutoSizeTextTypeUniformWithConfiguration(part(0.07f), part(0.18f), 1, TypedValue.COMPLEX_UNIT_PX);
        frequency.setOnClickListener(v -> nextStep());
        page.addView(frequency);
        // In the frequency's place while there is no radio: what to do.
        advice = text(0.082f, Color.WHITE, true);
        place(advice, 0.13f, 0.30f, 0.74f, 0.22f);
        page.addView(advice);
        help = text(0.062f, DIM, false);
        help.setText(R.string.open_phone_help);
        place(help, 0.13f, 0.54f, 0.74f, 0.18f);
        page.addView(help);
        band = button("");
        band.setOnClickListener(v -> choose("bands", "band"));
        page.addView(band);
        mode = button("");
        mode.setOnClickListener(v -> choose("modes", "mode"));
        page.addView(mode);
        mute = button("");
        mute.setOnClickListener(v -> link.send("mute", !state.optBoolean("mute")));
        page.addView(mute);
        ptt = new PttArea(this, this);
        place(ptt, 0, 0.645f, 1, 0.355f);
        page.addView(ptt);
        return page;
    }

    /** Without PTT its room goes to the rest. */
    private void layOut(boolean pttToo) {
        if (withPtt != null && withPtt == pttToo) {
            return;
        }
        withPtt = pttToo;
        if (pttToo) {
            place(reading, 0.2f, 0.085f, 0.6f, 0.10f);
            place(frequency, 0.115f, 0.19f, 0.77f, 0.20f);
            place(band, 0.07f, 0.41f, 0.273f, 0.212f);
            place(mode, 0.363f, 0.41f, 0.273f, 0.212f);
            place(mute, 0.657f, 0.41f, 0.273f, 0.212f);
        } else {
            place(reading, 0.2f, 0.11f, 0.6f, 0.10f);
            place(frequency, 0.09f, 0.22f, 0.82f, 0.21f);
            place(band, 0.11f, 0.46f, 0.38f, 0.212f);
            place(mode, 0.51f, 0.46f, 0.38f, 0.212f);
            place(mute, 0.22f, 0.692f, 0.56f, 0.212f);
        }
        ring.reach(pttToo ? 0.625f : 0.70f);
        main.requestLayout();
    }

    /** The phone's list (its bands, its modes) as buttons; a tap sends the choice. */
    private void choose(String list, String what) {
        final JSONArray names = state.optJSONArray(list);
        if (names == null || names.length() == 0) {
            return;
        }
        final ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(BG);
        scroll.setVerticalScrollBarEnabled(false);
        final int side = part(0.09f);
        scroll.setPadding(side, 0, side, 0);
        scroll.setClipToPadding(false);
        final GridLayout grid = new GridLayout(this);
        grid.setColumnCount(3);
        // Three rows fill the round glass with nothing cut; a longer list scrolls to its middle.
        grid.setPadding(0, part(0.17f), 0, part(0.17f));
        final int gap = part(0.01f), width = (part(1) - 2 * side) / 3;
        for (int i = 0; i < names.length(); ++i) {
            final String name = names.optString(i);
            final Button b = button(name);
            if (name.equals(state.optString(what))) {
                b.setBackground(Shapes.button(ACCENT, part(0.055f)));
            }
            b.setOnClickListener(v -> {
                link.send(what, name);
                closeChooser();
            });
            final GridLayout.LayoutParams p = new GridLayout.LayoutParams();
            p.width = width - 2 * gap;
            p.height = part(0.20f);
            p.setMargins(gap, gap, gap, gap);
            grid.addView(b, p);
        }
        scroll.addView(grid);
        chooser = scroll;
        main.setVisibility(View.GONE);
        root.addView(scroll, match());
        scroll.requestFocus();
        // From Android 13 on Back is asked for, and onBackPressed no longer
        // comes: without this it closed the app from the list (Wear OS 6).
        if (Build.VERSION.SDK_INT >= 33) {
            if (back == null) {
                back = (OnBackInvokedCallback) this::closeChooser;
            }
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, (OnBackInvokedCallback) back);
        }
    }

    private boolean closeChooser() {
        if (chooser == null) {
            return false;
        }
        root.removeView(chooser);
        chooser = null;
        if (Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback((OnBackInvokedCallback) back);
        }
        main.setVisibility(View.VISIBLE);
        root.requestFocus();
        return true;
    }

    @Override
    public void onBackPressed() {
        if (!closeChooser()) {
            super.onBackPressed();
        }
    }

    // --- PTT --------------------------------------------------------------

    @Override
    public void down() {
        if (mayTalk()) {
            talk.press(SystemClock.elapsedRealtime());
            begun();
        }
    }

    @Override
    public void tap() {
        if (talk.locked()) {
            up();           // a screen reader's; a finger's has ended it already
        } else if (mayTalk() && talk.tap(SystemClock.elapsedRealtime())) {
            begun();
        }
    }

    // On the air by a tap: the next touch ends it, wherever it falls.
    @Override
    public boolean dispatchTouchEvent(MotionEvent e) {
        if (e.getActionMasked() == MotionEvent.ACTION_DOWN) {
            ending = talk.locked();
            if (ending) {
                ptt.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                up();
            }
        }
        return ending || super.dispatchTouchEvent(e);
    }

    private boolean mayTalk() {
        // Dimmed, it may be a sleeve: the page is there only for the sound then.
        if (dim || quiet || !state.has("over") || state.optBoolean("tx") && !state.optBoolean("mine")) {
            return false;
        }
        if ("watch".equals(state.optString("mic")) && !tone && checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            say(getString(R.string.allow_mic));
            requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO}, 2);
            return false;
        }
        return true;
    }

    private void begun() {
        note = "";
        voiceOver = talk.over();
        if ("watch".equals(state.optString("mic"))) {
            voice.start(tone, block -> {
                final long over = voiceOver;
                if (over >= 0) {
                    link.voice(block, over);
                }
            });
        }
        root.setKeepScreenOn(true);
        if (talk.locked()) {
            awake.acquire(200000);      // longer than the longest over
        }
        ptt.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
        handler.removeCallbacks(beat);
        handler.post(beat);
        showState();
    }

    @Override
    public void up() {
        voice.stop();       // its last block goes before "let go"
        voiceOver = -1;
        talk.release(SystemClock.elapsedRealtime());
        stopped();
    }

    private void stopped() {
        Log.i("OksaWatch", "let go");
        root.setKeepScreenOn(false);
        awake.release();
        showState();
        follow();           // in the dark the over was all that kept the link
    }

    /** Ended by something else than the finger or the tap. */
    private void cut(String why) {
        voiceOver = -1;
        voice.stop();
        if (!why.isEmpty()) {
            note = why;
            noteAt = SystemClock.elapsedRealtime();
        }
        stopped();
    }

    private final Runnable beat = new Runnable() {
        @Override
        public void run() {
            follow();       // the screen's state, also when nobody has told of it
            final boolean on = talk.locked();
            talk.beat(SystemClock.elapsedRealtime());
            if (on && !talk.locked()) {
                buzz(0, 90, 90, 90);
                cut(getString(R.string.no_answer));
            }
            if (talk.busy()) {
                handler.postDelayed(this, 50);
            }
        }
    };

    private void say(String words) {
        note = words;
        noteAt = SystemClock.elapsedRealtime();
        showState();
    }

    private void buzz(long... pattern) {
        final Vibrator v = getSystemService(Vibrator.class);
        if (v != null && v.hasVibrator()) {
            v.vibrate(VibrationEffect.createWaveform(pattern, -1));
        }
    }

    // --- the crown --------------------------------------------------------

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (e.getAction() != MotionEvent.ACTION_SCROLL || !e.isFromSource(InputDevice.SOURCE_ROTARY_ENCODER)) {
            return super.dispatchGenericMotionEvent(e);
        }
        final float notch = -e.getAxisValue(MotionEvent.AXIS_SCROLL);
        if (chooser != null) {
            final float factor = ViewConfiguration.get(this).getScaledVerticalScrollFactor();
            chooser.scrollBy(0, Math.round(notch * factor));
            return true;
        }
        if (!state.optBoolean("connected") || state.optBoolean("tx") || quiet || talk.held()) {
            return true;
        }
        // A bezel gives whole notches, a crown small parts of one.
        turn += notch;
        final int whole = (int) turn;
        if (whole != 0) {
            turn -= whole;
            tune(whole);
        }
        return true;
    }

    private void tune(int steps) {
        shownHz = Math.floorDiv(shownHz, stepHz) * stepHz + steps * stepHz;
        lastTurnAt = SystemClock.elapsedRealtime();
        showFrequency();
        root.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK);
        // At most ten messages a second, however fast the crown turns.
        if (unsentSteps == 0) {
            handler.postDelayed(this::sendTune, 100);
        }
        unsentSteps += steps;
    }

    private void sendTune() {
        unsentSteps = 0;
        link.send("hz", shownHz);
    }

    private void nextStep() {
        int i = 0;
        while (i < STEPS.length && STEPS[i] != stepHz) {
            ++i;
        }
        stepHz = STEPS[(i + 1) % STEPS.length];
        stepShownAt = SystemClock.elapsedRealtime();
        handler.postDelayed(this::showState, 1600);
        showState();
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] what, int[] given) {
        super.onRequestPermissionsResult(code, what, given);
        if (code == 1) {
            link.start();
        }
        showState();
    }

    // --- the phone's state ------------------------------------------------

    @Override
    public void onState(JSONObject s) {
        if (!live) {
            return;         // on its way when the screen dimmed
        }
        resting = false;
        // The phone sends the lists first and after a change, not every time.
        for (String list : new String[]{"bands", "modes"}) {
            if (!s.has(list) && state.has(list)) {
                try {
                    s.put(list, state.opt(list));
                } catch (org.json.JSONException e) {
                    Log.w("OksaWatch", e.getMessage());
                }
            }
        }
        final boolean wasTx = state.optBoolean("tx") && state.optBoolean("mine");
        state = s;
        final long now = SystemClock.elapsedRealtime();
        final boolean held = talk.held();
        talk.state(s.optLong("n"), s.optLong("over"), s.optBoolean("mine"), now);
        voiceOver = talk.over();
        final int before = left;
        left = s.optInt("left", -1);
        if (talk.held() && left >= 0 && (before < 0 || before > 10 && left <= 10)) {
            buzz(0, 60, 80, 60);        // half a minute and ten seconds before the time limit
        }
        final boolean tx = s.optBoolean("tx") && s.optBoolean("mine");
        if (tx && !wasTx) {
            Log.i("OksaWatch", talk.locked() ? "on air, tapped on" : "on air");
            onAirSince = now;
            wasOnAir = true;
            buzz(0, 30);
        }
        if (held && !talk.held() && wasOnAir) {
            buzz(0, 90, 90, 90);        // ended without the finger
        }
        if (!tx && !talk.held()) {
            wasOnAir = false;
        }
        // The crown is ahead of the phone: its older frequency does not jump back in.
        if (now - lastTurnAt > 700) {
            shownHz = s.optLong("hz");
        }
        if (held && !talk.held()) {
            // Refused or ended: nobody listens. In the dark its reason is kept
            // for when the watch is looked at.
            cut(dim ? s.optString("why") : "");
        } else {
            showState();
        }
    }

    @Override
    public void onQuiet(boolean now) {
        Log.i("OksaWatch", "quiet " + now);
        quiet = now;
        if (now && talk.held()) {
            buzz(0, 90, 90, 90);
            talk.linkGone(SystemClock.elapsedRealtime());
            cut(getString(R.string.lost_ended));
        } else if (!now && !note.isEmpty()) {
            noteAt = SystemClock.elapsedRealtime();
        }
        showState();
    }

    @Override
    public void onLink(boolean there) {
        if (!there) {
            final boolean held = talk.held();
            talk.linkGone(SystemClock.elapsedRealtime());
            state = new JSONObject();
            if (held) {
                buzz(0, 90, 90, 90);
                cut(getString(R.string.lost_ended));
            }
        }
        quiet = false;
        showState();
    }

    private static String shown(long hz) {
        return String.format(Locale.ROOT, "%d.%03d.%02d", hz / 1000000, hz / 1000 % 1000, hz / 10 % 100);
    }

    private void showFrequency() {
        final SpannableString s = new SpannableString(shown(shownHz));
        // The digit the crown turns.
        final int at = s.length() - (stepHz >= 10000 ? 5 : stepHz >= 1000 ? 4 : stepHz >= 100 ? 2 : 1);
        if (at >= 0 && !quiet && !state.optBoolean("tx")) {
            s.setSpan(new ForegroundColorSpan(BLUE), at, at + 1, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
            s.setSpan(new UnderlineSpan(), at, at + 1, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        }
        frequency.setText(s);
        frequency.setTextColor(quiet ? DIM : Color.WHITE);
        frequency.setContentDescription(shown(shownHz) + ", " + stepWords());
    }

    private String stepWords() {
        return stepHz >= 1000 ? getString(R.string.step_khz, stepHz / 1000) : getString(R.string.step_hz, stepHz);
    }

    private static void show(View v, boolean on) {
        v.setVisibility(on ? View.VISIBLE : View.GONE);
    }

    private void showState() {
        hear();
        final long now = SystemClock.elapsedRealtime();
        final boolean on = state.optBoolean("connected"), tx = state.optBoolean("tx") && !quiet;
        final boolean allowed = link == null || link.allowed();
        root.setBackgroundColor(resting || dim ? Color.BLACK : BG);
        ptt.dim(dim);
        if (resting || dim && !on) {    // the last frequency in grey, nothing to press
            for (View v : new View[]{band, mode, mute, ptt, advice, help}) {
                show(v, false);
            }
            show(frequency, true);
            ring.show(Float.NaN, false);
            reading.setText("OksaSDR");
            reading.setTextColor(DIM);
            frequency.setText(shown(shownHz));
            frequency.setTextColor(DIM);
            return;
        }
        layOut(state.has("over"));
        show(frequency, on);
        show(band, on);
        show(mode, on);
        show(mute, on);
        show(ptt, on && state.has("over"));
        show(advice, !on);
        advice.setText(!allowed ? R.string.allow : link != null && link.phoneThere() ? R.string.no_radio : R.string.open_phone);
        show(help, !on && allowed && (link == null || !link.phoneThere()));
        advice.setOnClickListener(allowed ? null : v -> askBluetooth());
        ring.show(on && !quiet ? (float) state.optDouble("dbm", -127) : Float.NaN, tx);
        if (!on) {
            reading.setText("OksaSDR");
            reading.setTextColor(DIM);
            return;
        }
        // The longest of these ("100 W · SWR 1.2") stays inside the ring.
        reading.setTextSize(TypedValue.COMPLEX_UNIT_PX, part(tx ? 0.064f : 0.078f));
        if (quiet) {
            reading.setText(R.string.lost);
            reading.setTextColor(AMBER);
        } else if (tx) {
            final String w = String.valueOf(Math.round(state.optDouble("w")));
            reading.setText(state.has("swr") ? getString(R.string.power_swr, w, String.format(Locale.ROOT, "%.1f", state.optDouble("swr"))) : getString(R.string.power, w));
            reading.setTextColor(Color.WHITE);
        } else if (stepShownAt > 0 && now - stepShownAt < 1500) {
            reading.setText(stepWords());
            reading.setTextColor(Color.WHITE);
        } else {
            reading.setText(state.optString("s"));
            reading.setTextColor(BLUE);
        }
        showFrequency();
        band.setText(state.optString("band"));
        mode.setText(state.optString("mode"));
        final boolean muted = state.optBoolean("mute");
        mute.setText(muted ? R.string.muted : R.string.mute);
        mute.setBackground(Shapes.button(muted ? RED : BUTTON, part(0.055f)));
        // The phone takes nothing but PTT while the radio transmits.
        for (Button b : new Button[]{band, mode, mute}) {
            b.setEnabled(!tx && !quiet);
            b.setAlpha(tx || quiet ? 0.4f : 1f);
            show(b, !dim);
        }
        if (dim) {                  // few lit points: the frequency and that it transmits
            frequency.setTextColor(DIM);
            reading.setTextColor(DIM);
        }
        showPtt(tx, now);
    }

    private void showPtt(boolean tx, long now) {
        final boolean mine = state.optBoolean("mine");
        final String why = state.optString("why");
        final boolean taps = state.optBoolean("tap");
        ptt.taps(taps);
        ptt.soon(tx && mine && talk.held() && left >= 0);
        if (!note.isEmpty() && !quiet && now - noteAt > NOTE_MS) {
            note = "";
        }
        if (quiet) {
            final boolean wasTx = state.optBoolean("tx") || !note.isEmpty();
            ptt.show(getString(wasTx ? R.string.lost_help : R.string.lost), "", BUTTON, AMBER, wasTx);
        } else if (tx && mine) {
            final long s = (now - onAirSince) / 1000;
            final String time = String.format(Locale.ROOT, "%d:%02d", s / 60, s % 60);
            ptt.show(getString(talk.locked() ? R.string.on_air_tapped : R.string.on_air),
                    !talk.held() ? time : left >= 0 ? getString(R.string.on_air_left, left) : getString(taps ? R.string.on_air_tap : R.string.on_air_mine, time), RED, Color.WHITE, false);
        } else if (tx) {
            ptt.show(getString(R.string.on_air), getString(R.string.on_air_phone), DARK_RED, Color.WHITE, false);
        } else if (talk.held()) {
            ptt.show(getString(R.string.keying), getString(R.string.keying_help), AMBER, BG, false);
        } else if (!note.isEmpty() || !why.isEmpty()) {
            ptt.show(note.isEmpty() ? why : note, "", BUTTON, AMBER, true);
        } else {
            final String mic = state.optString("mic");
            final long txHz = state.optLong("txhz");
            ptt.show(getString(taps ? R.string.tap : R.string.hold), txHz > 0 ? getString(R.string.tx_on, shown(txHz))
                    : getString("watch".equals(mic) ? R.string.mic_watch : "radio".equals(mic) ? R.string.mic_radio : R.string.mic_phone), BUTTON, Color.WHITE, false);
        }
    }
}
