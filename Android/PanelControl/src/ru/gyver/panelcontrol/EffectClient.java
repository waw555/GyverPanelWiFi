package ru.gyver.panelcontrol;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.HttpURLConnection;
import java.net.InetSocketAddress;
import java.net.SocketTimeoutException;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.TimeUnit;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

final class EffectClient {
    static final int SCROLL_TEXT = -1;
    private static final int UDP_PORT = 2390;
    private static final String CATALOG_PREFIX = "$18 LE:[";
    private static final Pattern ACTIVE_EFFECT = Pattern.compile("(?:^\\$18 |\\|)EF:(-?\\d+)(?:[|;]|$)");
    private final String host;

    EffectClient(String host) {
        this.host = host;
    }

    static final class Effect {
        final int id;
        final String name;

        Effect(int id, String name) {
            this.id = id;
            this.name = name;
        }

        @Override public String toString() {
            return name;
        }
    }

    List<Effect> loadCatalog() throws IOException {
        String catalog;
        try {
            String response = exchange(new InetSocketAddress(host, UDP_PORT), "$18 99;", CATALOG_PREFIX);
            int end = response.indexOf("]", CATALOG_PREFIX.length());
            if (end < 0) throw new IOException("Неполный список эффектов");
            catalog = response.substring(CATALOG_PREFIX.length(), end);
        } catch (IOException ignored) {
            // Large UDP lists can be fragmented by the local network.
            catalog = http("effects", null);
        }
        List<Effect> effects = parseCatalog(catalog);
        effects.add(Math.min(1, effects.size()), new Effect(SCROLL_TEXT, "Бегущая строка"));
        return effects;
    }

    static List<Effect> parseCatalog(String catalog) throws IOException {
        String[] names = catalog.split(",", -1);
        List<Effect> result = new ArrayList<>();
        for (int id = 0; id < names.length; id++) {
            String name = names[id].trim();
            // The firmware leaves an empty slot for a retired ID.
            if (!name.isEmpty()) result.add(new Effect(id, name));
        }
        if (result.isEmpty()) throw new IOException("Список эффектов пуст");
        return result;
    }

    void activate(Effect effect) throws IOException {
        if (effect.id == SCROLL_TEXT) {
            http("control", "action=scrollText&configured=1");
            return;
        }
        InetSocketAddress panel = new InetSocketAddress(host, UDP_PORT);
        String response;
        try {
            response = exchange(panel, "$8 0 " + effect.id + ";", "$18 ");
        } catch (SocketTimeoutException ignored) {
            // The command can be applied even if the response is lost.
            response = exchange(panel, "$18 2;", "$18 ");
        }
        if (activeEffect(response) != effect.id) {
            throw new IOException("Панель не подтвердила выбор эффекта");
        }
    }

    static int activeEffect(String response) throws IOException {
        Matcher match = ACTIVE_EFFECT.matcher(response);
        if (!match.find()) throw new IOException("Панель не сообщила активный эффект");
        try {
            return Integer.parseInt(match.group(1));
        } catch (NumberFormatException e) {
            throw new IOException("Некорректный номер эффекта", e);
        }
    }

    static String exchange(InetSocketAddress panel, String command, String prefix) throws IOException {
        byte[] payload = command.getBytes(StandardCharsets.US_ASCII);
        byte[] buffer = new byte[4096];
        try (DatagramSocket socket = new DatagramSocket()) {
            socket.connect(panel);
            socket.send(new DatagramPacket(payload, payload.length, panel));
            DatagramPacket packet = new DatagramPacket(buffer, buffer.length);
            long deadline = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(1200);
            for (;;) {
                long remaining = TimeUnit.NANOSECONDS.toMillis(deadline - System.nanoTime());
                if (remaining <= 0) throw new SocketTimeoutException("Панель не ответила по UDP");
                socket.setSoTimeout((int) remaining);
                packet.setLength(buffer.length);
                socket.receive(packet);
                int length = packet.getLength();
                while (length > 0 && buffer[length - 1] == 0) length--;
                String response = new String(buffer, 0, length, StandardCharsets.UTF_8);
                if (response.startsWith(prefix)) return response;
            }
        }
    }

    private String http(String endpoint, String postBody) throws IOException {
        HttpURLConnection connection =
            (HttpURLConnection) new URL("http://" + host + "/api/v1/" + endpoint).openConnection();
        connection.setConnectTimeout(2500);
        connection.setReadTimeout(2500);
        connection.setInstanceFollowRedirects(false);
        try {
            if (postBody != null) {
                byte[] bytes = postBody.getBytes(StandardCharsets.US_ASCII);
                connection.setRequestMethod("POST");
                connection.setRequestProperty("Content-Type", "application/x-www-form-urlencoded");
                connection.setRequestProperty("X-Panel-Control", "1");
                connection.setDoOutput(true);
                connection.setFixedLengthStreamingMode(bytes.length);
                try (OutputStream output = connection.getOutputStream()) {
                    output.write(bytes);
                }
            }
            int status = connection.getResponseCode();
            boolean success = status >= 200 && status < 300;
            try (InputStream input = success ? connection.getInputStream() : connection.getErrorStream()) {
                ByteArrayOutputStream output = new ByteArrayOutputStream();
                if (input != null) {
                    byte[] buffer = new byte[512];
                    for (int read; (read = input.read(buffer)) != -1;) {
                        if (output.size() + read > 8192) throw new IOException("Ответ панели слишком длинный");
                        output.write(buffer, 0, read);
                    }
                }
                String response = new String(output.toByteArray(), StandardCharsets.UTF_8).trim();
                if (!success) throw new IOException(response.isEmpty() ? "HTTP " + status : response);
                return response;
            }
        } finally {
            connection.disconnect();
        }
    }
}
