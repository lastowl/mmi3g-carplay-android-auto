package de.audi.tghu.media.app;

import de.audi.atip.audio.HMIAudioService;
import de.audi.atip.base.Framework;
import de.audi.atip.hmi.modelaccess.ListModelApp;
import java.lang.reflect.Field;

/** What the CarPlay / Android Auto entry needs from the media menus. Callers catch everything. */
public class SmartphoneAccess {
	private static final int AUX = 9;
	/** Audi's channel for sound the unit plays from files: SD card, USB, Jukebox and Wi-Fi share it. */
	private int CHANNEL = 640;
	/** Audi's own messages to the radio: it lost the sound; take it back. */
	private static final int RADIO_LOST = 47, RADIO_BACK = 71;
	private boolean open;               // the channel really was ours
	private boolean ours;               // CarPlay asked for the channel and no other source was chosen since
	private int before, source;         // what was heard before: channel, media source (-1: not media)
	private final SourceController c;

	public SmartphoneAccess(Object c) { this.c = (SourceController) c; }

	public ListModelApp list(int id) { return c.getListModel(id); }

	/** What Audi's code does at the end of a press on one of its own rows. */
	public boolean pressed(int id) { return c.getListModel(id).fireEvent(1); }

	private HMIAudioService service() throws Exception {
		AudioManager a = c.mediaTerminal.getAudioManager();
		Field[] f = AudioManager.class.getDeclaredFields();
		for (int i = 0; i < f.length; i++)
			if (f[i].getType() == HMIAudioService.class) {
				f[i].setAccessible(true);
				return (HMIAudioService) f[i].get(a);
			}
		return null;
	}

	/** CarPlay came to the front: it is the chosen source now. Audi's own player stops, and CarPlay's
	 * sound gets the file player's channel, so it is heard whatever was chosen before. The radio
	 * loses the sound as it does when any other source is chosen. */
	public String front() throws Exception {
		AudioManager a = c.mediaTerminal.getAudioManager();
		int term = c.mediaTerminal.getTerminalID();
		boolean focus = a.hasAudioFocus();
		HMIAudioService s = service();
		int now = s.getActiveEntertainmentConnection(term);
		String was = "source=" + c.getActiveSourceType() + " focus=" + focus + " channel=" + now + " ours=" + ours;
		if (!ours) {
			before = now;
			source = focus ? c.getActiveSourceType() : -1;
		}
		if (focus) {
			c.deactivateActiveSource();
			c.unmarkActiveSource();
		} else {
			Framework.getMessageDistributor().sendMessage(RADIO_LOST);
			a.setAudioFocus(true);
		}
		ours = true;
		open = false;
		try {
			s.requestAndFadeToConnection(CHANNEL, term);
		} catch (Throwable t) {
			return was + " refused " + t + " aux=" + c.activateSource(AUX);
		}
		return was + " asked=" + CHANNEL;
	}

	private int last, started;
	private String seen = "";

	/** Somebody else has the sound now, whoever chose it and wherever (menus, dash): that channel, else 0. */
	public int lost() throws Exception {
		if (!ours || !open)
			return 0;
		int now = service().getActiveEntertainmentConnection(c.mediaTerminal.getTerminalID());
		if (CHANNEL != 640) {
			int st = service().getStatus(CHANNEL, c.mediaTerminal.getTerminalID());
			return st == 5 || st == 6 ? now : 0;
		}
		return now > 0 && now != CHANNEL ? now : 0;
	}

	/** For the log: each change of the channel that has the sound. Null: as before. */
	public String trace() throws Exception {
		int term = c.mediaTerminal.getTerminalID();
		HMIAudioService s = service();
		if (s == null)
			return null;
		int now = s.getActiveEntertainmentConnection(term);
		String r = "channel=" + now + " status=" + s.getStatus(now, term) + " fm=" + s.getStatus(520, term) + " c827=" + s.getStatus(827, term) + " focus=" + c.mediaTerminal.getAudioManager().hasAudioFocus() + " source=" + c.getActiveSourceType();
		if (r.equals(seen))
			return null;
		seen = r;
		return r;
	}

	/** Every 0.7 s after front(): is the channel really open? Null: nothing new. For the log; ends with "open",
	 * or after about 14 s with AUX. Status: 0 heard, 1 fading in, 2 started, 3 asked, 4 paused, 5 stopped, 6 stopping. */
	public String check(int round) throws Exception {
		if (!ours)
			return "end other_source";
		int term = c.mediaTerminal.getTerminalID();
		HMIAudioService s = service();
		int now = s.getActiveEntertainmentConnection(term), st = s.getStatus(CHANNEL, term);
		if (round == 1) {
			last = -1;
			started = 0;
		}
		String r = "channel=" + now + " status=" + st + " round=" + round;
		if (st == 0 && (now == CHANNEL || CHANNEL != 640))
			open = true;
		if (open)
			return "end open " + r;
		if (st == 2 && ++started == 3) {
			s.fadeToConnection(CHANNEL, term);
			return r + " fade_asked";
		}
		if (st == 3 && round == 6 && before > 0 && before != CHANNEL) {
			int b = s.getStatus(before, term);
			s.releaseConnection(before, term);
			return r + " released=" + before + " its_status=" + b;
		}
		if (round >= 20)
			return "end not_open " + r + " aux=" + c.activateSource(AUX);
		if (st == last)
			return null;
		last = st;
		return r;
	}

	/** Another source was chosen: the channel is that one's business now. */
	public void other() { ours = false; }

	public boolean isOurs() { return ours; }

	/* What the dash says: the source's name on top of its media page (Audi writes plain text there for every
	 * source) and our row in its source list. Audi's own name is kept and put back. */
	private static final String NAME = "CarPlay / Android Auto", NO_PHONE = "Phone not connected";
	private static final int DASH = 1, SOURCE_NAME = 21163, ROWS = 20641;
	private String audis = "", rowText = NAME;

	private static boolean mine(String s) { return NAME.equals(s) || NO_PHONE.equals(s); }

	/* The page itself. Audi keeps the page of its own last source, AUX for example, whose texts are fixed. While
	 * CarPlay is the source the dash gets the page Audi has for music from a phone: our name on top, own lines
	 * below. Audi's rules (CombiD4STEntSMM, kombiMediaA2DP): 20363 kind of content 1, 20512 and 21142 on: that page;
	 * 21107 0: the name; 21146 on: the lines, 21038 first. Only the dash's copies (terminal 1) are changed. The
	 * screen's copies (terminal 0) always hold Audi's own values: they go back into the dash afterwards. */
	private static final int[] PAGE = { 21107, 21146, 21142, 20512, 20363 };
	private static final int[] PAGE_OURS = { 0, 1, 1, 1, 1 };
	private static final int[] LINES = { 21038, 21432, 21149, 20485, 20480, 21433, 21154, 21434, 20478, 21153 };
	private boolean pageOurs;
	private String[] linesAudi;

	private int[] values(int term) {
		int[] v = new int[PAGE.length];
		for (int i = 0; i < v.length; i++)
			v[i] = c.getChoiceModel(term, PAGE[i]).getValue();
		return v;
	}

	private static String text(int[] v) {
		StringBuffer b = new StringBuffer();
		for (int i = 0; i < v.length; i++)
			b.append(i > 0 ? "," : "").append(v[i]);
		return b.toString();
	}

	/** Null: nothing changed. Numbers only in the note: the lines may hold a song's name. */
	public String dashPage() {
		if (!c.mediaTerminal.supportsCombiDisplay() || (!ours && !pageOurs))
			return null;
		int[] now = values(DASH), want = ours ? PAGE_OURS : values(0);
		boolean begin = ours && !pageOurs, changed = begin || !ours;
		for (int i = 0; i < now.length; i++)
			changed |= now[i] != want[i];
		if (!changed)
			return null;
		String r = (ours ? "ours" : "audis") + " dash=" + text(now) + " screen=" + text(values(0)) + " source=" + c.getActiveSourceType();
		if (begin) {
			linesAudi = new String[LINES.length];
			for (int i = 0; i < LINES.length; i++)
				linesAudi[i] = c.getLabelModel(DASH, LINES[i]).getText();
		}
		pageOurs = ours;
		for (int i = 0; i < LINES.length; i++) {
			String is = c.getLabelModel(DASH, LINES[i]).getText();
			if (ours)
				c.getLabelModel(DASH, LINES[i]).setText("");
			else if (is == null || is.length() == 0) // Audi wrote nothing of its own since
				c.getLabelModel(DASH, LINES[i]).setText(linesAudi[i] == null ? "" : linesAudi[i]);
		}
		for (int i = 0; i < PAGE.length; i++)
			if (now[i] != want[i])
				c.getChoiceModel(DASH, PAGE[i]).setValue(want[i]);
		c.mediaTerminal.getCombiHandler().flushTitleLineGroup();
		return r + " now=" + text(values(DASH));
	}

	/** Every round. Only writes when something is different. Null: nothing done. */
	public String dash(boolean noPhone) {
		if (!c.mediaTerminal.supportsCombiDisplay())
			return null;
		String done = null, want = noPhone ? NO_PHONE : ours ? NAME : null;
		String is = c.getLabelModel(DASH, SOURCE_NAME).getText();
		if (!mine(is))
			audis = is == null ? "" : is;
		if (want == null && mine(is))
			want = audis;
		if (want != null && !want.equals(is)) {
			c.getLabelModel(DASH, SOURCE_NAME).setText(want);
			c.mediaTerminal.getCombiHandler().flushTitleLineGroup();
			done = "name=" + (mine(want) ? want : "audis");
		}
		String row = noPhone ? NO_PHONE : NAME;
		if (!row.equals(rowText)) {
			rowText = row;
			ListModelApp m = c.getListModel(ROWS);
			if (m.getLength() > 1) {
				m.setCell(1, 1, new de.audi.atip.hmi.model.TextListCell(row));
				c.flushSourceListGroup();
				done = (done == null ? "" : done + " ") + "row=" + row;
			}
		}
		return done;
	}

	/** Our row in the media list and in the dash's: grey or not (cell 5). */
	public String available(boolean yes) {
		int n = 0;
		int[] ids = { 21413, ROWS };
		for (int i = 0; i < ids.length; i++) {
			ListModelApp m = c.getListModel(ids[i]);
			if (m.getLength() > 1) {
				m.setCell(1, 5, new de.audi.atip.hmi.model.IntegerListCell(yes ? 1 : 0));
				n++;
			}
		}
		c.flushSourceListGroup();
		return "rows=" + n;
	}

	/** The RADIO button while the Radio screen is still the one behind CarPlay: Audi would change the band.
	 * The person wants the radio back, so do that. */
	public void radioBack() {
		ours = false;
		c.mediaTerminal.getAudioManager().setAudioFocus(false);
		Framework.getMessageDistributor().sendMessage(RADIO_BACK);
	}

	/** The phone is gone: what was heard before comes back, unless something else was chosen. */
	public String gone() throws Exception {
		if (!ours)
			return "nothing_to_do";
		ours = false;
		if (source >= 0)
			return "source=" + source + " back=" + c.activateSource(source);
		c.mediaTerminal.getAudioManager().setAudioFocus(false);
		Framework.getMessageDistributor().sendMessage(RADIO_BACK);
		return "radio_asked channel=" + before;
	}
}
