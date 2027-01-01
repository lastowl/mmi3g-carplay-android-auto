package smartphone;

import java.io.File;
import java.io.FileOutputStream;

import org.dsi.ifc.wlan.Profile;

/** What the car's own Wi-Fi is called, for wireless CarPlay and Android Auto: the phone is told it over Bluetooth. Audi's network
 * service reports it to Audi's menus; we listen in. Kept in memory only, never logged: the key is in it. */
public final class Wifi {
	static final String FILE = "/dev/shmem/smartphone-wifi";
	private static String last = "";
	private static int radio = -1;
	private static Profile[] known;

	private static boolean plain(String s, int least, int most) {
		if (s == null || s.length() < least || s.length() > most) return false;
		for (int i = 0; i < s.length(); i++) if (s.charAt(i) < 32 || s.charAt(i) > 126) return false;
		return true;
	}

	/** The lines for our program, or "" when there is nothing a phone could join. crypto: Audi's numbers, 3 and up are WPA. */
	static String lines(int radio, String ssid, String key, int crypto, int channel) {
		String head = "radio=" + radio + "\n";
		if (!plain(ssid, 1, 32)) return head + "state=no_name\n";
		if (crypto < 3) return head + "state=not_wpa\n";
		if (!plain(key, 8, 63)) return head + "state=no_key\n";
		return head + "state=ok\nssid=" + ssid + "\npass=" + key + "\nchannel=" + channel + "\ncrypto=" + crypto + "\n";
	}

	private static void tell() {
		Profile p = null;
		if (known != null) for (int i = 0; i < known.length; i++) if (known[i] != null && (p == null || known[i].isActive())) p = known[i];
		String key = null;
		if (p != null && p.getKeys() != null) {
			int n = p.getKeyNumber();
			String[] k = p.getKeys();
			if (n >= 0 && n < k.length) key = k[n];
			if (!plain(key, 8, 63)) for (int i = 0; i < k.length; i++) if (plain(k[i], 8, 63)) { key = k[i]; break; }
		}
		String t = p == null ? "radio=" + radio + "\nstate=no_profile\n" : lines(radio, p.getSSID(), key, p.getCryptoModel(), p.getChannel());
		if (t.equals(last)) return;
		try {
			/* written beside and put in place by our program's reader rule: the last line says that it is whole */
			FileOutputStream o = new FileOutputStream(FILE);
			try {
				o.write((t + "end=1\n").getBytes("ISO-8859-1"));
			} finally {
				o.close();
			}
			last = t;
		} catch (Exception e) {
			new File(FILE).delete();
		}
		int a = t.indexOf("state="), b = t.indexOf('\n', a);
		Entry.note("wifi " + t.substring(a, b) + " radio=" + radio);
	}

	public static synchronized void profiles(Profile[] p, int flag) {
		try {
			known = p;
			tell();
		} catch (Throwable e) {
			Entry.note("wifi " + e.getClass().getName());
		}
	}

	public static synchronized void radio(int state, int flag) {
		try {
			radio = state;
			if (known != null) tell();
		} catch (Throwable e) {
			Entry.note("wifi " + e.getClass().getName());
		}
	}
}
