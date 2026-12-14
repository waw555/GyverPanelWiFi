package ru.gyver.panelcontrol;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.ActivityNotFoundException;
import android.content.pm.PackageManager;
import android.net.ConnectivityManager;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.RouteInfo;
import android.net.Uri;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import java.net.InetAddress;
import java.io.IOException;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import android.os.Bundle;
import android.text.InputType;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.Spinner;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;

public final class PanelActivity extends Activity {
    private WebView web;
    private LinearLayout quickEffects;
    private Spinner effectPicker;
    private Button activateEffect;
    private Button openSettings;
    private EffectClient effectClient;
    private int effectRequest;
    private final ExecutorService effectWorker = Executors.newSingleThreadExecutor();
    private EditText address;
    private TextView message;
    private String currentHost;
    private ConnectivityManager connectivity;
    private Network panelNetwork;
    private ValueCallback<Uri[]> fileSelection;
    private static final String LOCAL_NETWORK = "android.permission.ACCESS_LOCAL_NETWORK";

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        connectivity = (ConnectivityManager) getSystemService(Context.CONNECTIVITY_SERVICE);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
          @Override public WindowInsets onApplyWindowInsets(View view, WindowInsets insets) {
            if (android.os.Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets edges = insets.getInsets(
                    WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
                view.setPadding(edges.left, edges.top, edges.right, edges.bottom);
            } else {
                view.setPadding(0, insets.getSystemWindowInsetTop(), 0, insets.getSystemWindowInsetBottom());
            }
            return insets;
          }
        });
        LinearLayout toolbar = new LinearLayout(this);
        address = new EditText(this);
        address.setHint("IP панели");
        address.setSingleLine(true);
        address.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        address.setText(getPreferences(MODE_PRIVATE).getString("panel_address", ""));
        toolbar.addView(address, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        Button connect = new Button(this);
        connect.setText("Открыть");
        connect.setOnClickListener(new View.OnClickListener() {
            @Override public void onClick(View view) { connect(); }
        });
        toolbar.addView(connect);
        root.addView(toolbar);
        message = new TextView(this);
        message.setText("Введите локальный IPv4-адрес панели с прошивкой v1.16");
        root.addView(message);

        quickEffects = new LinearLayout(this);
        quickEffects.setOrientation(LinearLayout.VERTICAL);
        int padding = Math.round(16 * getResources().getDisplayMetrics().density);
        quickEffects.setPadding(padding, padding, padding, padding);
        TextView effectLabel = new TextView(this);
        effectLabel.setText("Эффект");
        effectPicker = new Spinner(this, Spinner.MODE_DIALOG);
        effectPicker.setPrompt("Выберите эффект");
        effectPicker.setId(View.generateViewId());
        effectLabel.setLabelFor(effectPicker.getId());
        quickEffects.addView(effectLabel);
        quickEffects.addView(effectPicker);
        activateEffect = new Button(this);
        activateEffect.setText("Включить эффект");
        activateEffect.setEnabled(false);
        activateEffect.setOnClickListener(view -> activateSelectedEffect());
        quickEffects.addView(activateEffect);
        openSettings = new Button(this);
        openSettings.setText("Параметры и настройки панели");
        openSettings.setEnabled(false);
        openSettings.setOnClickListener(view -> showPanelSettings());
        quickEffects.addView(openSettings);
        root.addView(quickEffects);
        web = new WebView(this);
        web.setVisibility(View.GONE);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.getSettings().setAllowContentAccess(false);
        web.setWebChromeClient(new WebChromeClient() {
            @Override public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback,
                                                        FileChooserParams params) {
                if (fileSelection != null) fileSelection.onReceiveValue(null);
                fileSelection = callback;
                try {
                    // Android document providers often label firmware files as generic binary data.
                    Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                    intent.addCategory(Intent.CATEGORY_OPENABLE);
                    intent.setType("*/*");
                    startActivityForResult(intent, 87);
                } catch (ActivityNotFoundException e) {
                    fileSelection.onReceiveValue(null);
                    fileSelection = null;
                }
                return true;
            }
        });
        web.setWebViewClient(new WebViewClient() {
            @Override public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                Uri uri = request.getUrl();
                return !"http".equals(uri.getScheme()) || !java.util.Objects.equals(uri.getHost(), currentHost) ||
                    (uri.getPort() != -1 && uri.getPort() != 80);
            }
            @Override public void onPageFinished(WebView view, String url) {
                if (message.getText().toString().equals("Подключение…")) message.setText("");
            }
            @Override public void onReceivedError(WebView view, WebResourceRequest request, WebResourceError error) {
                if (request.isForMainFrame()) {
                    message.setText("Панель недоступна (" + error.getDescription() +
                        "). Проверьте IP и подключение к тому же Wi‑Fi или PanelAP.");
                }
            }
        });
        root.addView(web, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        setContentView(root);
        if (!address.getText().toString().isEmpty()) connect();
    }

    private void connect() {
        String host = address.getText().toString().trim();
        if (host.startsWith("http://")) host = Uri.parse(host).getHost();
        if (host == null) host = "";
        if (!isLocalAddress(host)) {
            message.setText("Укажите локальный IPv4-адрес, например 192.168.4.1");
            return;
        }
        if (android.os.Build.VERSION.SDK_INT >= 37 &&
                checkSelfPermission(LOCAL_NETWORK) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{LOCAL_NETWORK}, 88);
            return;
        }
        panelNetwork = findPanelNetwork(host);
        connectivity.bindProcessToNetwork(panelNetwork);
        currentHost = host;
        getPreferences(MODE_PRIVATE).edit().putString("panel_address", host).apply();
        effectClient = new EffectClient(host);
        showQuickEffects();
    }

    private void showQuickEffects() {
        web.stopLoading();
        web.loadUrl("about:blank");
        web.setVisibility(View.GONE);
        quickEffects.setVisibility(View.VISIBLE);
        openSettings.setEnabled(true);
        activateEffect.setEnabled(false);
        effectPicker.setAdapter(null);
        message.setText("Загрузка списка эффектов…");
        EffectClient client = effectClient;
        int request = ++effectRequest;
        effectWorker.execute(() -> {
            try {
                List<EffectClient.Effect> effects = client.loadCatalog();
                runOnUiThread(() -> {
                    if (request != effectRequest) return;
                    ArrayAdapter<EffectClient.Effect> adapter = new ArrayAdapter<>(this,
                        android.R.layout.simple_spinner_item, effects);
                    adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
                    effectPicker.setAdapter(adapter);
                    activateEffect.setEnabled(true);
                    message.setText("");
                });
            } catch (IOException error) {
                reportEffectError(request, "Список эффектов недоступен", error);
            }
        });
    }

    private void activateSelectedEffect() {
        EffectClient.Effect selected = (EffectClient.Effect) effectPicker.getSelectedItem();
        if (selected == null) return;
        EffectClient client = effectClient;
        int request = ++effectRequest;
        activateEffect.setEnabled(false);
        openSettings.setEnabled(false);
        effectWorker.execute(() -> {
            try {
                client.activate(selected);
                runOnUiThread(() -> {
                    if (request != effectRequest) return;
                    activateEffect.setEnabled(true);
                    openSettings.setEnabled(true);
                    message.setText("Включён эффект «" + selected.name + "»");
                });
            } catch (IOException error) {
                reportEffectError(request, "Не удалось включить эффект", error);
            }
        });
    }

    private void reportEffectError(int request, String title, IOException error) {
        runOnUiThread(() -> {
            if (request != effectRequest) return;
            activateEffect.setEnabled(effectPicker.getSelectedItem() != null);
            openSettings.setEnabled(true);
            message.setText(title + ". " + error.getLocalizedMessage());
        });
    }

    private void showPanelSettings() {
        ++effectRequest;
        quickEffects.setVisibility(View.GONE);
        web.setVisibility(View.VISIBLE);
        message.setText("Подключение…");
        web.loadUrl("http://" + currentHost + "/");
    }

    @Override public void onBackPressed() {
        if (web.getVisibility() == View.VISIBLE && effectClient != null) showQuickEffects();
        else super.onBackPressed();
    }

    private Network findPanelNetwork(String host) {
        try {
            InetAddress destination = InetAddress.getByName(host);
            Network best = null, fallback = null;
            int prefix = 0;
            for (Network network : connectivity.getAllNetworks()) {
                NetworkCapabilities capabilities = connectivity.getNetworkCapabilities(network);
                LinkProperties links = connectivity.getLinkProperties(network);
                if (capabilities == null || links == null ||
                        !(capabilities.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) ||
                          capabilities.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET))) continue;
                if (fallback == null) fallback = network;
                for (RouteInfo route : links.getRoutes()) {
                    int length = route.getDestination().getPrefixLength();
                    if (length > prefix && route.matches(destination)) {
                        prefix = length;
                        best = network;
                    }
                }
            }
            return best != null ? best : fallback;
        } catch (java.net.UnknownHostException e) {
            return null;
        }
    }

    @Override public void onRequestPermissionsResult(int code, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(code, permissions, results);
        if (code != 88) return;
        if (results.length > 0 && results[0] == PackageManager.PERMISSION_GRANTED) connect();
        else message.setText("Разрешите приложению доступ к локальной сети.");
    }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        super.onActivityResult(code, result, data);
        if (code == 87 && fileSelection != null) {
            fileSelection.onReceiveValue(WebChromeClient.FileChooserParams.parseResult(result, data));
            fileSelection = null;
        }
    }

    private static boolean isLocalAddress(String host) {
        String[] parts = host.split("\\.", -1);
        if (parts.length != 4) return false;
        int[] number = new int[4];
        for (int i = 0; i < number.length; ++i) {
            if (!parts[i].matches("0|[1-9][0-9]{0,2}")) return false;
            number[i] = Integer.parseInt(parts[i]);
            if (number[i] > 255) return false;
        }
        return number[0] == 10 || (number[0] == 172 && number[1] >= 16 && number[1] <= 31) ||
            (number[0] == 192 && number[1] == 168) || (number[0] == 169 && number[1] == 254);
    }

    @Override protected void onDestroy() {
        ++effectRequest;
        effectWorker.shutdownNow();
        if (fileSelection != null) fileSelection.onReceiveValue(null);
        if (panelNetwork != null) connectivity.bindProcessToNetwork(null);
        if (web != null) {
            ((ViewGroup) web.getParent()).removeView(web);
            web.destroy();
        }
        super.onDestroy();
    }
}
