package smartphone;

import de.audi.atip.hmi.model.IntegerListCell;
import de.audi.atip.hmi.model.ListCell;
import de.audi.atip.hmi.model.TextListCell;
import de.audi.atip.hmi.modelaccess.ListModelApp;
import de.audi.tghu.media.app.SmartphoneAccess;
import java.io.File;
import java.io.FileOutputStream;

/** The CarPlay / Android Auto row in the MEDIA source list. Nothing here may stop the menus loading. */
public class Entry implements Runnable {
	static final String REQUEST = "/dev/shmem/smartphone-open";
	static final String TRYING = "/HBpersistence/smartphone-trying";
	static final String OTHER = "/dev/shmem/smartphone-other";   // another source was chosen (menus or dash)
	static final String FRONT = "/dev/shmem/smartphone-front";   // our program: CarPlay came to the front
	static final String SHOWING = "/dev/shmem/smartphone-showing"; // our program: CarPlay is in front now
	static final String SIRI = "/dev/shmem/smartphone-siri";       // the speech button was pressed
	static final int LIST = 21413;      // the Jukebox row's list; ours is its second row
	static final int DASH = 20641;      // the same list for the dash
	static final String NO_PHONE = "/dev/shmem/smartphone-nophone"; // the card: our source was chosen, and no phone is there
	static final String READY = "/dev/shmem/smartphone-ready";   // the card: our program runs and answers the row
	static boolean sawReady, isReady;    // the row is grey until then
	static final long startedAt = System.currentTimeMillis();
	static int dashBad;
	private static final Directions directions = new Directions();
	static final String GONE = "/dev/shmem/smartphone-gone";     // the card: the phone is gone, or the program
	static SmartphoneAccess media;
	static final String LEFT = "/dev/shmem/smartphone-left";     // our program: a source button left CarPlay
	/* CarPlay has priority: only a person's choice takes the sound from it. A choice is a row, a source button
	 * or the radio; a source that starts without one just before (a card or disc read late, a phone that
	 * connects) is stopped again and CarPlay gets the sound back. */
	static volatile long personAt;
	static volatile String wants;       // a source started by itself: decided two rounds later
	static int waited, back;
	static long backSince;
	static boolean skipLeave;

	static boolean person() { return System.currentTimeMillis() - personAt < 5000L && System.currentTimeMillis() >= personAt; }
	static volatile boolean ownDoing;   // a source changes because we asked for it

	/** The dash has its own pictures (Audi's CombiSign): 23 is the mobile phone. 68, the Jukebox, looked like a CD there. */
	static final int DASH_ICON = 23;

	/* Row cells: 0 Audi label, 1 text, 2 the dash's picture, 3 state word, 4 which name to show
	 * (0 state word, 1 Audi label, 2 our text), 5 available, 6 icon (0 Jukebox, 1 ours). */
	public static void add(Object controller) {
		try {
			Thread t = new Thread(new Entry());
			t.setDaemon(true);
			t.start();
		} catch (Throwable t) {
			// the mark stays: the next start is Audi's own
		}
		try {
			media = new SmartphoneAccess(controller);
			row(media.list(LIST), 0, 1, 68);
		} catch (Throwable t) {
			// the menus work without our row
		}
		try {
			ListModelApp d = media.list(DASH);
			note("dash_rows=" + d.getLength());
			if (d.getLength() == 1)         // Audi fills it only in cars whose dash shows sources
				row(d, 11, 0, DASH_ICON);
		} catch (Throwable t) {
			// the same for the dash
		}
	}

	/** An older version in the car never says that it is ready: then the row can be used after three minutes, as before. */
	static boolean ready() {
		if (new File(READY).exists())
			return sawReady = true;
		long up = System.currentTimeMillis() - startedAt;
		return !sawReady && (up > 180000L || up < 0L);   // below 0: the clock was set meanwhile
	}

	static void row(ListModelApp m, int label, int icon, int sign) {
		int[] v = { label, 0, sign, 2, 2, 0, icon, 0, 0 };
		ListCell[] c = new ListCell[v.length];
		for (int i = 0; i < v.length; i++)
			c[i] = new IntegerListCell(v[i]);
		c[1] = new TextListCell("CarPlay / Android Auto");
		m.setMaxRows(2);
		m.addRow(c);
	}

	/** The menus are still working some time after they came up: the next start may use this again.
	 * Until then the mark that smartphone.sh made stays, and the next start is without us. */
	public void run() {
		try {
			new java.io.FileOutputStream("/dev/shmem/smartphone-menus").close(); // smartphone-card.sh need not wait longer
		} catch (Throwable t) {
			// then it waits its usual time
		}
		try {
			Thread.sleep(20000L);
			new File(TRYING).delete();
		} catch (Throwable t) {
			// as above
		}
		File front = new File(FRONT), siri = new File(SIRI);
		File gone = new File(GONE);
		int waiting = 0, later = 0;
		while (true) {
			try {
				Thread.sleep(700L);
				Online.check();
				boolean r = ready();
				if (r != isReady) {
					note("ready " + r + " " + media.available(r));
					isReady = r;
				}
				if (gone.delete()) {
					later = 0;
					note("gone " + media.gone());
				}
				if (decide() | front.delete()) {
					ownDoing = true;
					try {
						note("front " + media.front());
					} finally {
						ownDoing = false;
					}
					later = 1;
				} else if (later > 0) {
					String s;
					ownDoing = true;
					try {
						s = media.check(later++);
					} finally {
						ownDoing = false;
					}
					if (s != null)
						note("check " + s);
					if (s != null && s.startsWith("end"))
						later = 0;
				}
				try {
					String d = media.dash(new File(NO_PHONE).exists() && !new File(SHOWING).exists());
					if (d != null)
						note("dash " + d);
					d = media.dashPage();
					if (d != null)
						note("dash_page " + d);
				} catch (Throwable t) {
					if (dashBad++ == 0)
						note("dash " + t);
				}
				try {
					String d = directions.round();
					if (d != null)
						note("directions " + d);
				} catch (Throwable t) {
					if (dashBad++ < 3)
						note("directions " + t);
				}
				int lost = media.lost();
				if (lost > 0) {
					if (wants == null)
						note("lost_to channel=" + lost);
					automatic("source channel " + lost);
				}
				String tr = media.trace();
				if (tr != null)
					note("sound " + tr);
				waiting = siri.exists() ? waiting + 1 : 0;
				if (waiting >= 3) {            // nobody took it: the program is gone, the button is Audi's again
					siri.delete();
					new File(SHOWING).delete();
					waiting = 0;
				}
			} catch (Throwable t) {
				// Audi's player goes on as it was
			}
		}
	}

	/** A press on our row: ask the CarPlay program to open. Others go on to Audi's code. */
	public static boolean selected(int model, int row) {
		note("list " + model + " row " + row);
		if ((model != LIST && model != DASH) || row != 1) {
			personAt = System.currentTimeMillis();
			other("list " + model + " " + row);
			return false;
		}
		if (!ready())                       // grey: nobody would answer
			return true;
		try {
			new FileOutputStream(REQUEST).close();
		} catch (Throwable t) {
			// nobody to ask: the menu simply stays as it is
		}
		if (model == DASH) {
			// already in front: our program has nothing to open, but the sound may have gone to another source (AUX)
			try {
				if (new File(SHOWING).exists())
					new FileOutputStream(FRONT).close();
			} catch (Throwable t) {
				// as above
			}
			// Audi's own rows always tell the dash that they were pressed; without it the dash does nothing
			try {
				note("dash_told " + media.pressed(DASH));
			} catch (Throwable t) {
				note("dash_told " + t);
			}
		}
		return true;
	}

	/** Another source was chosen. Our program leaves CarPlay if it is in front, and only then. */
	public static void typed(int model) {
		personAt = System.currentTimeMillis();
		if (model != 1013)                  // the MEDIA button itself: our program sees it
			other("button " + model);
	}

	public static void activated(int source) {
		automatic("source " + source);
	}

	/** The wheel's speech button (140001; 140002..4 are its long, double and off): Siri's while CarPlay is
	 * in front, else Audi's. step 0 pressed, 1 typed, 2 released. */
	public static boolean speech(int id, int step) {
		try {
			if (id < 140001 || id > 140004 || !new File(SHOWING).exists())
				return false;
			if (id == 140001 && step == 0)
				new FileOutputStream(SIRI).close();
			return true;
		} catch (Throwable t) {
			return false;
		}
	}

	/** The radio took the sound, from its button, the menus or the dash. */
	public static void radio(boolean on) {
		if (on && !ownDoing) {
			personAt = System.currentTimeMillis();
			other("source radio");
		}
	}

	/** The RADIO button pressed on the Radio screen (step 0; 1: that step ends). True: not Audi's. */
	public static boolean band(int step) {
		try {
			if (step == 1) {
				boolean s = skipLeave;
				skipLeave = false;
				return s;
			}
			if (media == null || !media.isOurs())
				return false;
			skipLeave = true;
			personAt = System.currentTimeMillis();
			note("radio_button");
			other("source radio");
			try {
				de.audi.tghu.tuner.app.SmartphoneTuner.closeBandScreen();
			} catch (Throwable t) {
				note("band_screen " + t);
			}
			media.radioBack();
			return true;
		} catch (Throwable t) {
			return false;
		}
	}

	/** Called from inside Audi's code: whatever goes wrong here must never stop what Audi was doing. */
	static void automatic(String what) {
		try {
			automatic0(what);
		} catch (Throwable e) {
			try {
				note("automatic " + e);
			} catch (Throwable x) {
			}
		}
	}

	private static void automatic0(String what) throws Exception {
		if (ownDoing)
			return;
		long now = System.currentTimeMillis();
		String by = null;
		if (what.startsWith("source channel"))
			by = now - autoAt < 5000L && now >= autoAt ? "just before" : null;
		else
			try {
				by = byItself();
			} catch (Throwable e) {
				note("by_itself " + e);     // then it counts as a person's choice
			}
		if (media == null || !media.isOurs() || by == null || person()) {
			if (by == null)
				personAt = now;
			other(what);
			return;
		}
		autoAt = now;
		if (wants == null) {
			waited = 0;
			wants = what + " by " + by;
		}
	}
	static volatile long autoAt;

	/** The ways in Audi's code by which a source starts without a person: a card, disc or list was read, a
	 * device finished starting, the unit woke up. Null: anything else, so a person. */
	static String byItself() {
		// the unit's Java has no getStackTrace(): read the printed one
		java.io.StringWriter text = new java.io.StringWriter();
		java.io.PrintWriter out = new java.io.PrintWriter(text);
		new Throwable().printStackTrace(out);
		out.flush();
		java.util.StringTokenizer lines = new java.util.StringTokenizer(text.toString(), "\r\n");
		while (lines.hasMoreTokens()) {
			String l = lines.nextToken().trim();
			int end = l.indexOf('('), dot = end > 0 ? l.lastIndexOf('.', end) : -1;
			if (!l.startsWith("at ") || dot < 3)
				continue;
			String m = l.substring(dot + 1, end), c = l.substring(3, dot);
			if (m.equals("updateMediaList") || m.equals("updateSlotInfo") || m.equals("sourceStartUpFinished")
					|| m.equals("audioControllable") || m.equals("processPowerEvent") || m.equals("deletionFinished")
					|| c.endsWith("DiscPlayerSourceListener") || (c.endsWith("HDDSource") && m.equals("a")))
				return c.substring(c.lastIndexOf('.') + 1) + "." + m;
		}
		return null;
	}

	/** Audi starts the source it had once more. */
	public static void again() {
		automatic("source again");
	}

	/** Every round. True: take the sound back now. */
	static boolean decide() {
		File left = new File(LEFT);
		if (left.exists()) {
			left.delete();
			personAt = System.currentTimeMillis();
		}
		String w = wants;
		if (w == null || ++waited < 2)
			return false;
		wants = null;
		long now = System.currentTimeMillis();
		if (now - backSince > 60000L || now < backSince) {
			backSince = now;
			back = 0;
		}
		if (person() || ++back > 6) {       // more than six times a minute: do not fight
			note("gives_way " + w + " back=" + back);
			other(w);
			return false;
		}
		note("keeps_priority over " + w);
		return true;
	}

	/** For the card's log. Only a few lines: the file is in memory. */
	static synchronized void note(String what) {
		if (++notes > 200)
			return;
		try {
			FileOutputStream f = new FileOutputStream("/dev/shmem/smartphone-notes.txt", true);
			f.write((System.currentTimeMillis() / 1000L % 100000L + " " + what + "\n").getBytes());
			f.close();
		} catch (Throwable t) {
			// as above
		}
	}
	static int notes;

	/** Rows and buttons only lead to a source; "source ..." says one really starts. */
	static void chosen(String what) {
		if (what.startsWith("source"))
			media.other();
	}

	static void other(String what) {
		if (ownDoing)
			return;
		if (media != null && !what.startsWith("list 21413 1"))
			chosen(what);
		try {
			FileOutputStream f = new FileOutputStream(OTHER);
			f.write((what + "\n").getBytes());
			f.close();
		} catch (Throwable t) {
			// as above
		}
	}
}
