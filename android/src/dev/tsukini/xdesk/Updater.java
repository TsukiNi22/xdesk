// Automatic updates: the version served by the host against the installed one, the APK installed by the system
package dev.tsukini.xdesk;

import static dev.tsukini.xdesk.MainActivity.version;
import static dev.tsukini.xdesk.Pins.pinnedConnection;
import static dev.tsukini.xdesk.Pins.readAll;

import android.app.AlertDialog;
import android.app.PendingIntent;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.os.Build;
import android.os.Handler;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

import javax.net.ssl.HttpsURLConnection;

final class Updater {
    private final MainActivity _app;
    private final Handler _ui;

    Updater(MainActivity app, Handler ui) {
        this._app = app;
        this._ui = ui;
    }

    // 1 when a > b, -1 when a < b ("1.2.10" > "1.2.9", suffixes like -pre ignored)
    static int compareVersions(String a, String b) {
        String[] x = a.split("[-+]")[0].split("\\.");
        String[] y = b.split("[-+]")[0].split("\\.");
        for (int i = 0; i < Math.max(x.length, y.length); ++i) {
            int u = i < x.length ? parseInt(x[i]) : 0;
            int v = i < y.length ? parseInt(y[i]) : 0;
            if (u != v) return u > v ? 1 : -1;
        }
        return 0;
    }

    static int parseInt(String s) {
        try {return Integer.parseInt(s.replaceAll("[^0-9]", ""));} catch (Exception e) {return 0;}
    }

    // asked: the user wants an answer even when nothing is new
    void check(boolean asked) {
        final String origin = this._app.host();
        final String fp = this._app.pin();
        new Thread(() -> {
            String remote = "";
            try {
                HttpsURLConnection c = pinnedConnection(origin + "/app/version", fp);
                if (c.getResponseCode() == 200) {
                    try (InputStream in = c.getInputStream()) {
                        remote = new String(readAll(in, 64), "UTF-8").trim();
                    }
                }
                c.disconnect();
            } catch (Exception e) {
                remote = "";
            }
            final String latest = remote;
            this._ui.post(() -> {
                if (latest.isEmpty()) {
                    if (asked) Toast.makeText(this._app, this._app.tr("No update available on the host", "Aucune mise à jour sur l'hôte"), Toast.LENGTH_SHORT).show();
                    return;
                }
                if (compareVersions(latest, version()) <= 0) {
                    if (asked) Toast.makeText(this._app, this._app.tr("xdesk is up to date (", "xdesk est à jour (") + version() + ")", Toast.LENGTH_SHORT).show();
                    return;
                }
                new AlertDialog.Builder(this._app)
                    .setTitle(this._app.tr("Update available", "Mise à jour disponible"))
                    .setMessage(version() + " -> " + latest + "\n\n" + this._app.tr("The update comes from the host (pinned certificate).", "La mise à jour vient de l'hôte (certificat épinglé)."))
                    .setPositiveButton(this._app.tr("Update", "Mettre à jour"), (d, w) -> this.downloadAndInstall(origin, fp))
                    .setNegativeButton(this._app.tr("Later", "Plus tard"), null)
                    .show();
            });
        }).start();
    }

    private void downloadAndInstall(String origin, String fp) {
        Toast.makeText(this._app, this._app.tr("Downloading the update...", "Téléchargement de la mise à jour..."), Toast.LENGTH_SHORT).show();
        new Thread(() -> {
            String error = "";
            try {
                File apk = new File(this._app.getCacheDir(), "update.apk");
                HttpsURLConnection c = pinnedConnection(origin + "/app/xdesk.apk", fp);
                c.setReadTimeout(60000);
                if (c.getResponseCode() != 200) throw new Exception("HTTP " + c.getResponseCode());
                try (InputStream in = c.getInputStream(); OutputStream out = new FileOutputStream(apk)) {
                    byte[] buffer = new byte[65536];
                    for (int n; (n = in.read(buffer)) > 0;) out.write(buffer, 0, n);
                }
                c.disconnect();
                this.install(apk);
            } catch (Exception e) {
                error = e.getMessage() == null ? e.toString() : e.getMessage();
            }
            final String err = error;
            if (!err.isEmpty()) this._ui.post(() -> Toast.makeText(this._app, this._app.tr("Update failed: ", "Échec de la mise à jour : ") + err, Toast.LENGTH_LONG).show());
        }).start();
    }

    // PackageInstaller session: the system asks the user (InstallReceiver opens its confirmation)
    private void install(File apk) throws Exception {
        PackageInstaller installer = this._app.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(this._app.getPackageName());
        int id = installer.createSession(params);
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (InputStream in = new FileInputStream(apk); OutputStream out = session.openWrite("xdesk.apk", 0, apk.length())) {
                byte[] buffer = new byte[65536];
                for (int n; (n = in.read(buffer)) > 0;) out.write(buffer, 0, n);
                session.fsync(out);
            }
            Intent intent = new Intent(this._app, InstallReceiver.class);
            int flags = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0);
            PendingIntent pending = PendingIntent.getBroadcast(this._app, id, intent, flags);
            session.commit(pending.getIntentSender());
        }
    }
}
