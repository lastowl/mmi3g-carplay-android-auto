package de.audi.tghu.tuner.app;

import de.audi.atip.hmi.modelaccess.HMIModelApp;

/** The RADIO button's band screen closes at once, as Audi's own timer (or its standby rule) closes it. */
public class SmartphoneTuner {
	public static void closeBandScreen() {
		((HMIModelApp) AbstractTuner.getModelPool().getModel(10145)).setStatus(1);
	}
}
