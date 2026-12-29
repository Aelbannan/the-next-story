package org.thenextstory;

import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;
import android.text.format.Formatter;
import android.util.Log;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.ProgressBar;

import dev.encounter.aurora.AuroraSurface;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.Arrays;
import java.util.concurrent.CountDownLatch;

/**
 * Runs the game in SDL's activity, after making sure that there is a disc image for it.
 *
 * <p>The game opens the image by path, which Android does not allow for a document of the file
 * picker. The picked image is therefore copied into {@link #getDiscDir}; whatever image is in there
 * is the one that the game runs with.
 */
public class TheNextStoryActivity extends SDLActivity {
    private static final String TAG = "TheNextStoryActivity";

    /** Sent by the launcher shortcut in res/xml/shortcuts.xml. */
    private static final String ACTION_CHANGE_DISC = "org.thenextstory.action.CHANGE_DISC";

    private static final int REQUEST_DISC = 0x4d44;
    private static final String STATE_CHOOSING_DISC = "org.thenextstory.choosingDisc";

    private static final String PARTIAL_SUFFIX = ".part";
    private static final byte[] RVZ_MAGIC = { 'R', 'V', 'Z', 1 };
    private static final byte[] WBFS_MAGIC = { 'W', 'B', 'F', 'S' };
    private static final byte[] WII_MAGIC = { 0x5d, 0x1c, (byte) 0x9e, (byte) 0xa3 };
    private static final int WII_MAGIC_OFFSET = 0x18;

    /** Released when mDisc is set, or when the activity ends without one. */
    private final CountDownLatch mDiscSettled = new CountDownLatch(1);
    private volatile File mDisc;
    private volatile boolean mDestroyed;
    private boolean mChoosingDisc;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Before SDL loads the game
        redirectOutput();
        File saves = new File(getDataDirectory(), "saves");
        saves.mkdirs();
        setEnvironment("TNS_SAVE_DIR", saves);

        super.onCreate(savedInstanceState);
        if (mBrokenLibraries) {
            return; // SDL shows the error
        }
        hideSystemBars();

        if (savedInstanceState != null && savedInstanceState.getBoolean(STATE_CHOOSING_DISC)) {
            mChoosingDisc = true; // Android ended the app behind the picker; its result follows
            return;
        }
        File disc = findDisc();
        if (disc != null && !ACTION_CHANGE_DISC.equals(getIntent().getAction())) {
            useDisc(disc);
        } else {
            askForDisc(getString(R.string.disc_message));
        }
    }

    @Override
    protected void onSaveInstanceState(Bundle outState) {
        super.onSaveInstanceState(outState);
        outState.putBoolean(STATE_CHOOSING_DISC, mChoosingDisc);
    }

    @Override
    protected void onDestroy() {
        mDestroyed = true;
        mDiscSettled.countDown(); // SDL waits for main()
        super.onDestroy();
        // The game's globals cannot be initialised a second time: the next launch needs a new process
        Process.killProcess(Process.myPid());
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            hideSystemBars();
        }
    }

    // ---------------------------------------------------------------------------------------------
    // SDL
    // ---------------------------------------------------------------------------------------------

    @Override
    protected String[] getLibraries() {
        return new String[] { "main" }; // SDL is linked into it
    }

    /** The settings go next to the saves, where the user can edit them. */
    @Override
    protected String[] getArguments() {
        return new String[] { "--config", new File(getDataDirectory(), "tns.ini").getAbsolutePath() };
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new AuroraSurface(context);
    }

    /** Aurora's window is resizable, for which SDL would allow portrait. */
    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
        super.setOrientationBis(w, h, resizable, "LandscapeLeft LandscapeRight");
    }

    /** Runs the game, on SDL's thread. The activity finishes when this returns. */
    @Override
    protected void main() {
        try {
            mDiscSettled.await();
        } catch (InterruptedException e) {
            return;
        }
        File disc = mDisc;
        if (disc == null || mDestroyed) {
            return;
        }
        setEnvironment("TNS_DISC_IMAGE", disc);
        super.main();
    }

    // ---------------------------------------------------------------------------------------------
    // Files
    // ---------------------------------------------------------------------------------------------

    /** Android/data/org.thenextstory/files, which a PC can reach over USB. */
    private File getDataDirectory() {
        File external = getExternalFilesDir(null);
        return external != null ? external : getFilesDir();
    }

    private File getDiscDir() {
        File dir = new File(getDataDirectory(), "disc");
        dir.mkdirs();
        return dir;
    }

    /** The image in getDiscDir(): one that was copied by importDisc(), or by the user with adb. */
    private File findDisc() {
        File[] discs = getDiscDir().listFiles((dir, name) -> {
            String lower = name.toLowerCase(java.util.Locale.ROOT);
            return lower.endsWith(".rvz") || lower.endsWith(".iso") || lower.endsWith(".wbfs");
        });
        if (discs == null || discs.length == 0) {
            return null;
        }
        Arrays.sort(discs);
        return discs[0];
    }

    private static void setEnvironment(String name, File value) {
        try {
            Os.setenv(name, value.getAbsolutePath(), true);
        } catch (ErrnoException e) {
            Log.e(TAG, "Cannot set " + name, e);
        }
    }

    /** The game logs to stdout and stderr, which Android discards. */
    private void redirectOutput() {
        File log = new File(getDataDirectory(), "tns.log");
        try (FileOutputStream out = new FileOutputStream(log)) {
            Os.dup2(out.getFD(), 1);
            Os.dup2(out.getFD(), 2);
        } catch (IOException | ErrnoException e) {
            Log.w(TAG, "Cannot log to " + log, e);
        }
    }

    // ---------------------------------------------------------------------------------------------
    // Choosing a disc image
    // ---------------------------------------------------------------------------------------------

    private void useDisc(File disc) {
        Log.i(TAG, "Disc image: " + disc);
        mDisc = disc;
        mDiscSettled.countDown();
    }

    private void askForDisc(String message) {
        File current = findDisc();
        AlertDialog.Builder dialog = new AlertDialog.Builder(this)
            .setTitle(R.string.disc_title)
            .setMessage(message)
            .setCancelable(false)
            .setPositiveButton(R.string.disc_choose, (d, which) -> openPicker());
        if (current != null) {
            dialog.setNegativeButton(android.R.string.cancel, (d, which) -> useDisc(current));
        } else {
            dialog.setNegativeButton(R.string.disc_quit, (d, which) -> finish());
        }
        dialog.show();
    }

    private void openPicker() {
        // None of the formats has a MIME type to filter by
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE)
            .setType("*/*");
        try {
            startActivityForResult(intent, REQUEST_DISC);
            mChoosingDisc = true;
        } catch (ActivityNotFoundException e) {
            askForDisc(getString(R.string.disc_error_no_picker));
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != REQUEST_DISC) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        mChoosingDisc = false;
        Uri uri = resultCode == RESULT_OK && data != null ? data.getData() : null;
        if (uri != null) {
            importDisc(uri);
        } else {
            askForDisc(getString(R.string.disc_message));
        }
    }

    private void importDisc(Uri uri) {
        ProgressBar progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        int padding = Math.round(24 * getResources().getDisplayMetrics().density);
        progress.setPadding(padding, padding, padding, padding);
        AlertDialog dialog = new AlertDialog.Builder(this)
            .setTitle(R.string.disc_copying)
            .setView(progress)
            .setCancelable(false)
            .show();
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        new Thread(() -> {
            File disc = null;
            String error = null;
            try {
                disc = copyDisc(uri, progress);
            } catch (DiscException e) {
                error = e.getMessage();
            } catch (IOException | RuntimeException e) { // providers throw all kinds of the latter
                Log.e(TAG, "Cannot copy " + uri, e);
                error = getString(R.string.disc_error_copy, e.getMessage());
            }

            File result = disc;
            String message = error;
            runOnUiThread(() -> {
                if (mDestroyed) {
                    return;
                }
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                dialog.dismiss();
                if (result != null) {
                    useDisc(result);
                } else {
                    askForDisc(message);
                }
            });
        }, "DiscImport").start();
    }

    /** A problem that is explained to the user as it is. */
    private static final class DiscException extends Exception {
        DiscException(String message) {
            super(message);
        }
    }

    /** Copies the image into getDiscDir(), in place of the one that is there. */
    private File copyDisc(Uri uri, ProgressBar progress) throws IOException, DiscException {
        File dir = getDiscDir();
        deleteFiles(dir, true); // left by an attempt that Android ended

        File partial = null;
        try (ParcelFileDescriptor fd = getContentResolver().openFileDescriptor(uri, "r")) {
            if (fd == null) {
                throw new IOException("the file provider returned nothing");
            }
            long size = fd.getStatSize(); // -1 if the provider streams the file
            progress.post(() -> progress.setIndeterminate(size <= 0));

            InputStream in = new FileInputStream(fd.getFileDescriptor());
            byte[] buffer = new byte[1 << 20];
            int count = readHeader(in, buffer);
            String extension = getDiscExtension(buffer, count);
            if (extension == null) {
                throw new DiscException(getString(R.string.disc_error_format));
            }
            long free = dir.getUsableSpace();
            if (size > free) {
                throw new DiscException(getString(R.string.disc_error_space,
                    Formatter.formatFileSize(this, size), Formatter.formatFileSize(this, free)));
            }

            partial = new File(dir, "disc" + extension + PARTIAL_SUFFIX);
            long copied = 0;
            try (FileOutputStream out = new FileOutputStream(partial)) {
                while (count > 0) {
                    if (mDestroyed) {
                        throw new IOException("the app was closed");
                    }
                    out.write(buffer, 0, count);
                    copied += count;
                    if (size > 0) {
                        int permille = (int) (copied * 1000 / size);
                        runOnUiThread(() -> progress.setProgress(permille));
                    }
                    count = in.read(buffer);
                }
                out.getFD().sync();
            }
            if (size > 0 && copied != size) {
                throw new IOException("only " + copied + " of " + size + " bytes could be read");
            }

            deleteFiles(dir, false);
            File disc = new File(dir, "disc" + extension);
            if (!partial.renameTo(disc)) {
                throw new IOException("cannot create " + disc);
            }
            return disc;
        } finally {
            if (partial != null) {
                partial.delete(); // nothing to delete after a success
            }
        }
    }

    /** Reads enough for getDiscExtension(). A stream may deliver less than that at once. */
    private static int readHeader(InputStream in, byte[] buffer) throws IOException {
        int length = 0;
        while (length < WII_MAGIC_OFFSET + WII_MAGIC.length) {
            int count = in.read(buffer, length, buffer.length - length);
            if (count < 0) {
                break;
            }
            length += count;
        }
        return length;
    }

    private static String getDiscExtension(byte[] header, int length) {
        if (hasMagic(header, length, 0, RVZ_MAGIC)) {
            return ".rvz";
        }
        if (hasMagic(header, length, 0, WBFS_MAGIC)) {
            return ".wbfs";
        }
        return hasMagic(header, length, WII_MAGIC_OFFSET, WII_MAGIC) ? ".iso" : null;
    }

    private static boolean hasMagic(byte[] header, int length, int offset, byte[] magic) {
        return length >= offset + magic.length
            && Arrays.equals(Arrays.copyOfRange(header, offset, offset + magic.length), magic);
    }

    private static void deleteFiles(File dir, boolean partial) {
        File[] files = dir.listFiles((d, name) -> name.endsWith(PARTIAL_SUFFIX) == partial);
        if (files != null) {
            for (File file : files) {
                file.delete();
            }
        }
    }

    // ---------------------------------------------------------------------------------------------
    // Window
    // ---------------------------------------------------------------------------------------------

    @SuppressWarnings("deprecation") // the flags, for Android 9 and 10
    private void hideSystemBars() {
        View decor = getWindow().getDecorView();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController controller = decor.getWindowInsetsController();
            if (controller != null) {
                controller.setSystemBarsBehavior(
                    WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                controller.hide(WindowInsets.Type.systemBars());
            }
        } else {
            decor.setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }
}
