package ru.gyver.panelcontrol;

import android.app.Activity;
import android.net.Uri;
import android.os.Bundle;
import android.text.InputType;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;

public final class PanelActivity extends Activity {
    private WebView web;
    private EditText address;
    private TextView message;
    private String currentHost;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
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
        web = new WebView(this);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.getSettings().setAllowContentAccess(false);
        web.setWebViewClient(new WebViewClient() {
            @Override public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                Uri uri = request.getUrl();
                return !"http".equals(uri.getScheme()) || !java.util.Objects.equals(uri.getHost(), currentHost) ||
                    (uri.getPort() != -1 && uri.getPort() != 80);
            }
            @Override public void onReceivedError(WebView view, WebResourceRequest request, WebResourceError error) {
                if (request.isForMainFrame()) {
                    message.setText("Панель недоступна. Проверьте IP и подключение к Wi-Fi.");
                }
            }
        });
        root.addView(web, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        setContentView(root);
        if (!address.getText().toString().isEmpty()) connect();
    }

    private void connect() {
        String host = address.getText().toString().trim();
        if (!isLocalAddress(host)) {
            message.setText("Укажите локальный IPv4-адрес, например 192.168.4.1");
            return;
        }
        currentHost = host;
        getPreferences(MODE_PRIVATE).edit().putString("panel_address", host).apply();
        message.setText("");
        web.loadUrl("http://" + host + "/");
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
        if (web != null) {
            ((ViewGroup) web.getParent()).removeView(web);
            web.destroy();
        }
        super.onDestroy();
    }
}
