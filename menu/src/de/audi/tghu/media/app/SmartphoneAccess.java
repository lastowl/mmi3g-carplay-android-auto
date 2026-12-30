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
