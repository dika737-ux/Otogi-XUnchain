package com.xunchain.otogi;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.ParcelFileDescriptor;
import android.provider.Settings;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;

public class OtogiActivity extends SDLActivity {

    private static final int REQ_PICK_ISO = 1001;
    private static OtogiActivity instance;

    // Jembatan JNI ke kode native C/Zig (src/android_entry.zig)
    private static native void nativeSetDataPaths(String internalDir, String externalDir);
    private static native void nativeOnIsoSelected(int fd, String uriString);
    private static native void nativeOnIsoCancelled();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        instance = this;
        super.onCreate(savedInstanceState);

        // Jaga layar tetap menyala saat bermain
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        enableImmersiveMode();

        // Siapkan direktori penyimpanan game, settings.ini, dan UDATA saves
        File internalDir = getFilesDir();
        File externalMediaDir = getExternalMediaDirs().length > 0 && getExternalMediaDirs()[0] != null
                ? getExternalMediaDirs()[0]
                : getExternalFilesDir(null);

        if (externalMediaDir != null && !externalMediaDir.exists()) {
            externalMediaDir.mkdirs();
        }

        // Kirim path Android ke runtime Zig/C sebelum SDL_main berjalan
        String extPath = (externalMediaDir != null) ? externalMediaDir.getAbsolutePath() : internalDir.getAbsolutePath();
        nativeSetDataPaths(internalDir.getAbsolutePath(), extPath);
    }

    @Override
    protected String[] getLibraries() {
        // Urutan wajib: SDL3 dimuat terlebih dahulu sebelum libotogi.so
        return new String[]{
                "SDL3",
                "otogi"
        };
    }

    @Override
    protected String getMainFunction() {
        return "SDL_main";
    }

    /**
     * Dipanggil dari C/Zig (JNI) saat pengguna menekan tombol "Select ISO" di UI RmlUi/ImGui
     */
    public static void openIsoPicker() {
        if (instance == null) return;
        instance.runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            instance.startActivityForResult(intent, REQ_PICK_ISO);
        });
    }

    /**
     * Opsional: Meminta izin MANAGE_EXTERNAL_STORAGE jika pengguna ingin memakai folder /sdcard/Otogi
     */
    public static void requestAllFilesAccess() {
        if (instance == null) return;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && !Environment.isExternalStorageManager()) {
            instance.runOnUiThread(() -> {
                try {
                    Intent intent = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
                    intent.setData(Uri.parse("package:" + instance.getPackageName()));
                    instance.startActivity(intent);
                } catch (Exception e) {
                    Intent intent = new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION);
                    instance.startActivity(intent);
                }
            });
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_ISO) {
            if (resultCode == Activity.RESULT_OK && data != null && data.getData() != null) {
                Uri uri = data.getData();
                try {
                    // Pertahankan izin baca URI agar bisa diakses ulang jika ekstraksi dilanjutkan
                    getContentResolver().takePersistableUriPermission(
                            uri,
                            Intent.FLAG_GRANT_READ_URI_PERMISSION
                    );
                } catch (SecurityException ignored) {
                }

                try {
                    // Buka File Descriptor (fd) mentah agar Zig (src/xiso.zig) dapat membaca partisi XDVDFS 0x18300000 secara acak (pread/seek)
                    ParcelFileDescriptor pfd = getContentResolver().openFileDescriptor(uri, "r");
                    if (pfd != null) {
                        int detachedFd = pfd.detachFd();
                        nativeOnIsoSelected(detachedFd, uri.toString());
                        return;
                    }
                } catch (Exception e) {
                    e.printStackTrace();
                }
            }
            nativeOnIsoCancelled();
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            enableImmersiveMode();
        }
    }

    private void enableImmersiveMode() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_FULLSCREEN
            );
        }
    }
}
