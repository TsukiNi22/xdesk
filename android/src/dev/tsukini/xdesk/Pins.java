// Addresses, certificate fingerprints and the connection that trusts one pinned certificate only
package dev.tsukini.xdesk;

import android.net.Uri;
import android.net.http.SslCertificate;
import android.os.Build;
import android.os.Bundle;
import android.webkit.WebView;

import java.io.InputStream;
import java.net.URL;
import java.security.MessageDigest;
import java.security.SecureRandom;
import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import java.util.Locale;

import javax.net.ssl.HostnameVerifier;
import javax.net.ssl.HttpsURLConnection;
import javax.net.ssl.SSLContext;
import javax.net.ssl.TrustManager;
import javax.net.ssl.X509TrustManager;

final class Pins {
    static final int DEFAULT_PORT = 47800;
    static final int TIMEOUT = 8000; // ms

    private Pins() {}

    // "host", "host:port", "https://host:port/..." -> "https://host:port" (null when invalid)
    static String normalize(String input) {
        String s = input == null ? "" : input.trim();
        if (s.isEmpty()) return null;
        if (s.startsWith("xdesk://")) s = s.substring(8);
        if (!s.contains("://")) s = "https://" + s;
        try {
            Uri uri = Uri.parse(s);
            if (!"https".equals(uri.getScheme()) || uri.getHost() == null || uri.getHost().isEmpty()) return null;
            int port = uri.getPort() > 0 ? uri.getPort() : DEFAULT_PORT;
            String h = uri.getHost();
            if (h.contains(":") && !h.startsWith("[")) h = "[" + h + "]"; // IPv6
            return "https://" + h + ":" + port;
        } catch (Exception e) {
            return null;
        }
    }

    static String clean(String fp) {
        return fp == null ? "" : fp.replaceAll("[^0-9A-Fa-f]", "").toLowerCase(Locale.ROOT);
    }

    static String pretty(String hex) {
        StringBuilder out = new StringBuilder();
        for (int i = 0; i + 1 < hex.length(); i += 2) {
            if (out.length() > 0) out.append(i % 16 == 0 ? "\n" : ":");
            out.append(hex.substring(i, i + 2).toUpperCase(Locale.ROOT));
        }
        return out.toString();
    }

    static String sha256(byte[] data) {
        try {
            byte[] d = MessageDigest.getInstance("SHA-256").digest(data);
            StringBuilder out = new StringBuilder();
            for (byte b: d) out.append(String.format(Locale.ROOT, "%02x", b & 0xff));
            return out.toString();
        } catch (Exception e) {
            return "";
        }
    }

    // Fingerprint of the certificate given to the WebView (DER from the saved state: works on every API level)
    static String fingerprintOf(SslCertificate cert) {
        if (cert == null) return "";
        try {
            if (Build.VERSION.SDK_INT >= 29 && cert.getX509Certificate() != null) return sha256(cert.getX509Certificate().getEncoded());
            Bundle b = SslCertificate.saveState(cert);
            byte[] der = b == null ? null : b.getByteArray("x509-certificate");
            return der == null ? "" : sha256(der);
        } catch (Exception e) {
            return "";
        }
    }

    // TLS context trusting ONLY the certificate whose sha256 is expected (empty expected: records it, trusts nothing else)
    private static final class PinTrust implements X509TrustManager {
        final String expected;
        String seen = "";

        PinTrust(String expected) {this.expected = expected;}

        @Override public void checkClientTrusted(X509Certificate[] chain, String auth) throws CertificateException {throw new CertificateException("client auth not used");}

        @Override public void checkServerTrusted(X509Certificate[] chain, String auth) throws CertificateException {
            if (chain == null || chain.length == 0) throw new CertificateException("no certificate");
            this.seen = sha256(chain[0].getEncoded());
            if (this.expected.isEmpty() || !MessageDigest.isEqual(this.seen.getBytes(), this.expected.getBytes())) throw new CertificateException("certificate not pinned");
        }

        @Override public X509Certificate[] getAcceptedIssuers() {return new X509Certificate[0];}
    }

    static HttpsURLConnection pinnedConnection(String url, String fp) throws Exception {
        SSLContext ctx = SSLContext.getInstance("TLS");
        ctx.init(null, new TrustManager[]{new PinTrust(fp)}, new SecureRandom());
        HttpsURLConnection c = (HttpsURLConnection) new URL(url).openConnection();
        c.setSSLSocketFactory(ctx.getSocketFactory());
        // The pin replaces the name check: the host certificate is self-signed for its LAN / tailnet addresses
        HostnameVerifier any = (h, s) -> true;
        c.setHostnameVerifier(any);
        c.setConnectTimeout(TIMEOUT);
        c.setReadTimeout(TIMEOUT);
        c.setRequestProperty("User-Agent", "xdesk-app/" + MainActivity.version());
        return c;
    }


    static byte[] readAll(InputStream in, int max) throws Exception {
        byte[] out = new byte[max];
        int size = 0;
        for (int n; size < max && (n = in.read(out, size, max - size)) > 0;) size += n;
        byte[] r = new byte[size];
        System.arraycopy(out, 0, r, 0, size);
        return r;
    }
}
