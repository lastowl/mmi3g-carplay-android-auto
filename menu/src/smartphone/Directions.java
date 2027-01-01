package smartphone;

import de.audi.atip.hmi.modelaccess.LabelModelApp;
import de.audi.atip.metrics.Distance;
import de.audi.atip.sysapp.SysApp;
import de.audi.tghu.navi.app.command.DSIResponseContainer;
import java.io.File;
import java.io.FileInputStream;

/** The phone's next turn as one line on the dash's navigation page: "300 yd  High Street".
 * Only while Audi's own navigation is not guiding; then the fields are Audi's alone. Nothing here notes a street. */
class Directions {
	static final String FILE = "/dev/shmem/smartphone-nav";
	static final int ROAD = 520;             // the road line; Audi writes it when the car comes to another road
	static final long OLD = 5000L;           // our program writes at least every 2 seconds

	private String audis = "", mine;         // Audi's text, kept to be put back; our text while it is there
	private String beat = "";
	private long beatAt;

	/** Every round of Entry. Null: nothing happened. Never returns the text itself. */
	String round() {
		String want = null;
		byte[] b = read();
		if (b == null && mine == null)
			return null;
		if (b != null)
			want = fresh(new String(b), System.currentTimeMillis()) ? line(b, Distance.getSystemUnit() == Distance.MILES) : null;
		if (want == null && mine == null)
			return null;
		LabelModelApp road = (LabelModelApp) (Object) SysApp.getInstance().getModelBank().getModel(ROAD);
		String is = road.getText();
		if (is == null)
			is = "";
		if (DSIResponseContainer.getInstance().isRgActive()) {
			// Audi's navigation guides: hands off. Only a line that is still ours must not stay under its guidance
			boolean had = mine != null;
			if (had && mine.equals(is))
				road.setText(audis);
			mine = null;
			return had ? "audi_guides" : null;
		}
		if (mine == null || !mine.equals(is))
			audis = is;                      // Audi's, also when it wrote over ours
		if (want == null) {
			if (mine.equals(is))
				road.setText(audis);
			mine = null;
			return "off";
		}
		boolean first = mine == null;
		if (!want.equals(is))
			road.setText(want);
		mine = want;
		return first ? "on" : null;
	}

	/** Our program is alive: its counter moves. */
	boolean fresh(String s, long now) {
		String n = value(s, "beat=");
		if (n == null || !n.equals(value(s, "end=")))
			return n == null ? false : now - beatAt < OLD && now >= beatAt;
		if (!n.equals(beat)) {
			beat = n;
			beatAt = now;
		}
		return now - beatAt < OLD && now >= beatAt;
	}

	static byte[] read() {
		FileInputStream f = null;
		try {
			if (!new File(FILE).exists())
				return null;
			f = new FileInputStream(FILE);
			byte[] b = new byte[2048];
			int n = 0, k;
			while (n < b.length && (k = f.read(b, n, b.length - n)) > 0)
				n += k;
			byte[] r = new byte[n];
			System.arraycopy(b, 0, r, 0, n);
			return r;
		} catch (Throwable t) {
			return null;
		} finally {
			try {
				if (f != null)
					f.close();
			} catch (Throwable t) {
				// read all the same
			}
		}
	}

	static String value(String s, String key) {
		int i = s.startsWith(key) ? 0 : s.indexOf("\n" + key);
		if (i < 0)
			return null;
		i += (i == 0 && s.startsWith(key) ? 0 : 1) + key.length();
		int e = s.indexOf('\n', i);
		return e < 0 ? null : s.substring(i, e);
	}

	/** The line for the dash, null: nothing to show. */
	static String line(byte[] b, boolean miles) {
		String s;
		try {
			s = new String(b, "UTF-8");
		} catch (Throwable t) {
			s = new String(b);
		}
		String n = value(s, "beat="), state = value(s, "state=");
		if (n == null || !n.equals(value(s, "end=")) || state == null)
			return null;
		if (state.equals("loading") || state.equals("rerouting"))
			return "...";
		if (!state.equals("active"))
			return null;
		String street = value(s, "street="), d = "";
		if (street == null || street.length() == 0)
			street = value(s, "road=");
		try {
			d = distance(Integer.parseInt(value(s, "turn_m=")), miles);
		} catch (Throwable t) {
			// no distance then
		}
		if (street == null || street.length() == 0)
			return d.length() == 0 ? null : d;
		return d.length() == 0 ? street : d + "  " + street;
	}

	/** Whole numbers only. Below ten metres the turn is here: no number. */
	static String distance(int m, boolean miles) {
		if (m < 10)
			return "";
		if (!miles)
			return m < 1000 ? round(m, m < 100 ? 10 : 50) + " m" : tenths((m + 50) / 100) + " km";
		int yards = (int) (m * 10000L / 9144L);
		if (yards < 440)                     // a quarter of a mile
			return round(yards, yards < 100 ? 10 : 50) + " yd";
		return tenths((int) ((m * 10000L + 804672L) / 1609344L)) + " mi";
	}

	private static int round(int v, int to) {
		int r = (v + to / 2) / to * to;
		return r == 0 ? to : r;
	}

	private static String tenths(int t) { return t >= 100 ? String.valueOf((t + 5) / 10) : t / 10 + "." + t % 10; }
}
