package smartphone;

import java.io.File;
import java.io.FileInputStream;

import de.audi.atip.hmi.modelaccess.ChoiceModelApp;
import de.audi.atip.sysapp.SysApp;
import de.audi.tghu.settings.app.umts.UmtsDefaultListener;
import org.dsi.ifc.dataconnection.DataConnectionStateStruct;

/** The phone gives the MMI internet: all of Audi's online items are told "connected", the way Audi's own network adapter mode does it,
 * but only while our program says so. Afterwards they get back what the car's own modem last said. */
public final class Online {
	/** Our program writes a new number in here every few seconds while the phone's internet is up. */
	static final String FILE = "/dev/shmem/smartphone-online";
	private static final long STALE = 15000L;
	/** Read by Audi's DataConnectionUtils.isLocalNetMode(). */
	public static volatile boolean on;
	private static UmtsDefaultListener listener;
	private static DataConnectionStateStruct real;
	private static int flag = 1;
	private static String last = "";
	private static long changed;

	/** What Audi's modem said, before it is acted upon. */
	public static synchronized void heard(UmtsDefaultListener l, DataConnectionStateStruct s, int f) {
		listener = l;
		if (s != null) {
			real = s;
			flag = f;
		}
	}

	private static String number() {
		if (!new File(FILE).exists()) return "";
		byte[] b = new byte[16];
		int n = 0;
		try {
			FileInputStream i = new FileInputStream(FILE);
			try {
				n = i.read(b);
			} finally {
				i.close();
			}
		} catch (Exception e) {
			return "";
		}
		return n > 0 ? new String(b, 0, n).trim() : "";
	}

	/** now: any clock that only goes forward. Returns what to do: 1 = came, -1 = went, 0 = nothing. */
	static int step(String number, long now) {
		if (number.length() == 0) {
			last = "";
		} else if (!number.equals(last)) {
			last = number;
			changed = now;
		}
		boolean want = number.length() > 0 && now - changed < STALE;
		if (want == on) return 0;
		on = want;
		return want ? 1 : -1;
	}

	private static long clock;

	/** From our own thread, about every 700 ms. */
	static void check() {
		clock += 700L;
		int s = step(number(), clock);
		if (s == 0) return;
		UmtsDefaultListener l;
		DataConnectionStateStruct r;
		int f;
		synchronized (Online.class) {
			l = listener;
			r = real;
			f = flag;
		}
		((ChoiceModelApp) (Object) SysApp.getInstance().getModelBank().getModel(1072)).setValue(on ? 1 : 0);
		if (l != null) l.updateStateDataConnection(r != null ? r : new DataConnectionStateStruct(4, 0), f);
		Entry.note("online=" + on + " told=" + (l != null) + " modem=" + (r == null ? -1 : r.getContextState()));
	}
}
