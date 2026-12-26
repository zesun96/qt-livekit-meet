package io.livekitcpp.meet;

import android.Manifest;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Insets;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowInsets;

import org.qtproject.qt.android.bindings.QtActivity;

public final class MeetActivity extends QtActivity {
    private boolean askedForNotifications;

    public void updateMeeting(boolean connected, boolean microphone) {
        runOnUiThread(() -> {
            Intent service = new Intent(this, MeetingService.class);
            if (!connected) {
                stopService(service);
                return;
            }
            try {
                startForegroundService(service.putExtra("mic", microphone));
            } catch (IllegalStateException | SecurityException unavailable) {
                // If the activity lost visibility during connection, retry on resume.
                return;
            }
            if (!askedForNotifications && Build.VERSION.SDK_INT >= 33 &&
                    checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
                askedForNotifications = true;
                requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, 4101);
            }
        });
    }

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT < 35) return;

        // Android 15+ draws the window behind the bars for target SDK 35.
        // Resize Qt's container so rendering and accessible touch bounds agree.
        View content = findViewById(android.R.id.content);
        content.setOnApplyWindowInsetsListener((view, windowInsets) -> {
            Insets safe = windowInsets.getInsets(WindowInsets.Type.systemBars()
                    | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
            view.setPadding(safe.left, safe.top, safe.right, safe.bottom);
            return windowInsets;
        });
        content.requestApplyInsets();
    }
}
