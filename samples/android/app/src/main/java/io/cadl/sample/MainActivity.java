package io.cadl.sample;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.Button;
import android.widget.ProgressBar;
import android.widget.TextView;

/**
 * Minimal cadl sample: loopback, RMS level meter, PCM dump toggle and a
 * 440 Hz tone, all driven through the cadl C++ device layer via JNI.
 */
public class MainActivity extends Activity {

    private static final int REQUEST_RECORD_AUDIO = 1;
    private static final long UI_POLL_INTERVAL_MS = 50;

    static {
        System.loadLibrary("cadl_sample_jni");
    }

    private final Handler handler = new Handler(Looper.getMainLooper());

    private TextView statusText;
    private ProgressBar levelBar;
    private Button loopbackButton;
    private Button toneButton;
    private Button dumpButton;

    private boolean dumpEnabled = false;

    private final Runnable uiPoller =
            new Runnable() {
                @Override
                public void run() {
                    statusText.setText(nativeGetStatus());
                    levelBar.setProgress((int) (nativeGetLevel() * 100));
                    handler.postDelayed(this, UI_POLL_INTERVAL_MS);
                }
            };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        statusText = findViewById(R.id.statusText);
        levelBar = findViewById(R.id.levelBar);
        loopbackButton = findViewById(R.id.loopbackButton);
        toneButton = findViewById(R.id.toneButton);
        dumpButton = findViewById(R.id.dumpButton);

        loopbackButton.setOnClickListener(v -> toggleLoopback());
        toneButton.setOnClickListener(v -> toggleTone());
        dumpButton.setOnClickListener(v -> toggleDump());

        handler.post(uiPoller);
    }

    @Override
    protected void onDestroy() {
        handler.removeCallbacks(uiPoller);
        if (nativeIsLoopbackActive()) {
            nativeStopLoopback();
        }
        if (nativeIsToneActive()) {
            nativeStopTone();
        }
        super.onDestroy();
    }

    private void toggleLoopback() {
        if (nativeIsLoopbackActive()) {
            nativeStopLoopback();
            return;
        }
        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO)
                != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(
                    new String[] {Manifest.permission.RECORD_AUDIO}, REQUEST_RECORD_AUDIO);
            return;
        }
        startLoopback();
    }

    private void startLoopback() {
        boolean started = nativeStartLoopback(getFilesDir().getAbsolutePath());
        if (!started) {
            statusText.setText("loopback start failed (is tone running?)");
        }
    }

    private void toggleTone() {
        if (nativeIsToneActive()) {
            nativeStopTone();
            return;
        }
        boolean started = nativeStartTone();
        if (!started) {
            statusText.setText("tone start failed (is loopback running?)");
        }
    }

    private void toggleDump() {
        dumpEnabled = !dumpEnabled;
        nativeSetDumpEnabled(dumpEnabled);
    }

    @Override
    public void onRequestPermissionsResult(
            int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQUEST_RECORD_AUDIO
                && grantResults.length > 0
                && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
            startLoopback();
        } else {
            statusText.setText("microphone permission denied");
        }
    }

    private static native boolean nativeStartLoopback(String dumpDir);

    private static native void nativeStopLoopback();

    private static native boolean nativeStartTone();

    private static native void nativeStopTone();

    private static native void nativeSetDumpEnabled(boolean enabled);

    private static native boolean nativeIsLoopbackActive();

    private static native boolean nativeIsToneActive();

    private static native float nativeGetLevel();

    private static native String nativeGetStatus();
}
