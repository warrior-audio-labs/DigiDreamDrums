#include "plugin.hpp"
#include <cmath>
#include <algorithm>
#include <vector>
#include <atomic>

static inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

// Spoken selector value (\"Part 3\") while the underlying param stays 1-6
// for patch/preset compatibility.
struct SelectedPartQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		float v = getValue();
		int n = std::isfinite(v) ? (int) std::round(clampf(v, 1.f, 6.f)) : 1;
		return string::f("Part %d", n);
	}
};

struct DigiDreamDrums : Module {
	enum ParamId {
		SELECTED_PART_PARAM,
		SELECTED_LAYER_PARAM,
		// Part group (editor params)
		PART_LEVEL_PARAM,
		PART_PAN_PARAM,
		PART_RESONATOR_SEND_PARAM,
		PART_BIT_REDUCTION_PARAM,
		PART_WAVE_FOLD_PARAM,
		PART_DRIVE_PARAM,
		// Layer source group (editor params)
		LAYER_SOURCE_PARAM,
		LAYER_PITCH_PARAM,
		LAYER_LEVEL_PARAM,
		// Layer pitch mod group (editor params)
		PITCH_MOD_SOURCE_PARAM,
		PITCH_MOD_AMOUNT_PARAM,
		PITCH_MOD_RATE_PARAM,
		// Layer amp env group (editor params)
		AMP_ENV_TYPE_PARAM,
		AMP_ATTACK_PARAM,
		AMP_RELEASE_PARAM,
		// Global resonator
		RESONATOR_MODE_PARAM,
		RESONATOR_DECAY_PARAM,
		RESONATOR_BODY_PARAM,
		RESONATOR_TUNE_PARAM,
		// Master
		SATURATION_PARAM,
		COMPRESSOR_PARAM,
		MIX_LEVEL_PARAM,
		PART_OUTPUT_MODE_PARAM,
		// Backing storage params (hidden from UI, saved by Rack)
		BACKING_PARAMS_BASE,
		BACKING_PARAMS_END = BACKING_PARAMS_BASE + 6 * (6 + 2 * 9),
		// CV mod slots (4)
		CV_MOD1_DEST_PARAM,
		CV_MOD1_AMOUNT_PARAM,
		CV_MOD2_DEST_PARAM,
		CV_MOD2_AMOUNT_PARAM,
		CV_MOD3_DEST_PARAM,
		CV_MOD3_AMOUNT_PARAM,
		CV_MOD4_DEST_PARAM,
		CV_MOD4_AMOUNT_PARAM,
		// Part mute/solo editor switches + appended backing stores (default off).
		SELECTED_PART_MUTE_PARAM,
		SELECTED_PART_SOLO_PARAM,
		PART_MUTE_STORE_BASE,
		PART_SOLO_STORE_BASE = PART_MUTE_STORE_BASE + 6,
		PARAMS_LEN = PART_SOLO_STORE_BASE + 6
	};

	enum PartField { PF_LEVEL=0, PF_PAN, PF_RES_SEND, PF_BIT, PF_FOLD, PF_DRIVE, PF_COUNT=6 };
	enum LayerField { LF_SOURCE=0, LF_PITCH, LF_LEVEL, LF_MOD_SOURCE, LF_MOD_AMOUNT, LF_MOD_RATE, LF_ENV_TYPE, LF_ATTACK, LF_RELEASE, LF_COUNT=9 };

	static int partBackingParamId(int part, int field) { return BACKING_PARAMS_BASE + part * (PF_COUNT + 2 * LF_COUNT) + field; }
	static int layerBackingParamId(int part, int layer, int field) { return BACKING_PARAMS_BASE + part * (PF_COUNT + 2 * LF_COUNT) + PF_COUNT + layer * LF_COUNT + field; }

	static int partMuteStoreParamId(int part) { return PART_MUTE_STORE_BASE + part; }
	static int partSoloStoreParamId(int part) { return PART_SOLO_STORE_BASE + part; }

	float getPartField(int part, int field) { return params[partBackingParamId(part, field)].getValue(); }
	void setPartField(int part, int field, float v) { params[partBackingParamId(part, field)].setValue(v); }
	float getLayerField(int part, int layer, int field) { return params[layerBackingParamId(part, layer, field)].getValue(); }
	void setLayerField(int part, int layer, int field, float v) { params[layerBackingParamId(part, layer, field)].setValue(v); }

	void copyPartsToBacking() {
		for (int p = 0; p < 6; p++) {
			setPartField(p, PF_LEVEL, parts[p].level);
			setPartField(p, PF_PAN, parts[p].pan);
			setPartField(p, PF_RES_SEND, parts[p].resonatorSend);
			setPartField(p, PF_BIT, parts[p].bitReduction);
			setPartField(p, PF_FOLD, parts[p].waveFold);
			setPartField(p, PF_DRIVE, parts[p].drive);
			params[partMuteStoreParamId(p)].setValue(parts[p].muted ? 1.f : 0.f);
			params[partSoloStoreParamId(p)].setValue(parts[p].soloed ? 1.f : 0.f);
			for (int l = 0; l < 2; l++) {
				const LayerState& ls = parts[p].layers[l];
				setLayerField(p, l, LF_SOURCE, (float)ls.source);
				setLayerField(p, l, LF_PITCH, ls.pitch);
				setLayerField(p, l, LF_LEVEL, ls.level);
				setLayerField(p, l, LF_MOD_SOURCE, (float)ls.modSource);
				setLayerField(p, l, LF_MOD_AMOUNT, ls.modAmount);
				setLayerField(p, l, LF_MOD_RATE, ls.modRate);
				setLayerField(p, l, LF_ENV_TYPE, (float)ls.envType);
				setLayerField(p, l, LF_ATTACK, ls.attack);
				setLayerField(p, l, LF_RELEASE, ls.release);
			}
		}
	}

	bool backingParamsLookUninitialized() {
		// Old patches won't have backing params; Rack may leave them at 0.
		// If everything is silent/default-zero, treat as uninitialized.
		bool anyLevel = false;
		for (int p = 0; p < 6; p++) {
			if (getPartField(p, PF_LEVEL) > 0.001f) anyLevel = true;
			for (int l = 0; l < 2; l++) {
				if (getLayerField(p, l, LF_LEVEL) > 0.001f) anyLevel = true;
			}
		}
		return !anyLevel;
	}

	void copyBackingToParts() {
		if (backingParamsLookUninitialized()) {
			// Keep internal defaults and seed backing params.
			copyPartsToBacking();
			return;
		}
		for (int p = 0; p < 6; p++) {
			parts[p].level = clampf(getPartField(p, PF_LEVEL), 0.f, 1.f);
			parts[p].pan = clampf(getPartField(p, PF_PAN), -1.f, 1.f);
			parts[p].resonatorSend = clampf(getPartField(p, PF_RES_SEND), 0.f, 1.f);
			parts[p].bitReduction = clampf(getPartField(p, PF_BIT), 0.f, 1.f);
			parts[p].waveFold = clampf(getPartField(p, PF_FOLD), 0.f, 1.f);
			parts[p].drive = clampf(getPartField(p, PF_DRIVE), 0.f, 1.f);
			parts[p].muted = params[partMuteStoreParamId(p)].getValue() > 0.5f;
			parts[p].soloed = params[partSoloStoreParamId(p)].getValue() > 0.5f;
			for (int l = 0; l < 2; l++) {
				LayerState& ls = parts[p].layers[l];
				ls.source = clamp((int)std::round(getLayerField(p, l, LF_SOURCE)), 0, 4);
				ls.pitch = clampf(getLayerField(p, l, LF_PITCH), -48.f, 48.f);
				ls.level = clampf(getLayerField(p, l, LF_LEVEL), 0.f, 1.f);
				ls.modSource = clamp((int)std::round(getLayerField(p, l, LF_MOD_SOURCE)), 0, 3);
				ls.modAmount = clampf(getLayerField(p, l, LF_MOD_AMOUNT), -48.f, 48.f);
				ls.modRate = clampf(getLayerField(p, l, LF_MOD_RATE), 0.1f, 50.f);
				ls.envType = clamp((int)std::round(getLayerField(p, l, LF_ENV_TYPE)), 0, 2);
				ls.attack = clampf(getLayerField(p, l, LF_ATTACK), 0.f, 2.f);
				ls.release = clampf(getLayerField(p, l, LF_RELEASE), 0.005f, 5.f);
			}
		}
	}
	enum InputId {
		ENUMS(PART_TRIGGER_INPUT, 6),
		ENUMS(PART_VOCT_INPUT, 6),
		ENUMS(CV_MOD_INPUT, 4),
		ENUMS(PART_MUTE_CV_INPUT, 6),
		INPUTS_LEN
	};
	enum OutputId {
		ENUMS(PART_OUTPUT, 6),
		MIX_LEFT_OUTPUT,
		MIX_RIGHT_OUTPUT,
		POLY_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	struct LayerState {
		int source = 0; // 0 sine,1 saw,2 HPF noise,3 LPF noise,4 BPF noise
		float pitch = 0.f; // semitones offset
		float level = 1.f;
		int modSource = 0; // 0 rise,1 fall,2 sine,3 random
		float modAmount = 0.f; // semitones
		float modRate = 4.f; // Hz
		int envType = 0; // 0 linear AR,1 exp AR,2 multi-peak AR
		float attack = 0.001f;
		float release = 0.2f;
	};

	struct PartState {
		float level = 0.8f;
		float pan = 0.f; // -1..1
		float resonatorSend = 0.f;
		float bitReduction = 0.f; // 0..1
		float waveFold = 0.f; // 0..1
		float drive = 0.f; // 0..1
		bool muted = false;
		bool soloed = false;
		LayerState layers[2];
	};

	PartState parts[6];

	// Engine state per part/layer
	struct LayerEngine {
		float phase = 0.f;
		float env = 0.f;
		float envPhase = 0.f; // for multi-peak
		bool gate = false;
		bool releasing = false;
		float modPhase = 0.f;
		float randomValue = 0.f;
		float noiseLP = 0.f;
		float noiseBP = 0.f;
		float noiseHP = 0.f;
	};
	struct PartEngine {
		LayerEngine layers[2];
		dsp::SchmittTrigger trig;
		float velocity = 1.f;
		// resonator delay line
		std::vector<float> delay;
		int delayPos = 0;
		float delayLp = 0.f;
	};
	PartEngine eng[6];

		int lastSelectedPart = -1;
		int lastSelectedLayer = -1;
		float lastParamSnapshot[PARAMS_LEN] = {};
	bool editorInitialized = false;
	std::atomic<bool> loadedFromJson{false};

	DigiDreamDrums() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam<SelectedPartQuantity>(SELECTED_PART_PARAM, 1.f, 6.f, 1.f, "Selected part");
		paramQuantities[SELECTED_PART_PARAM]->snapEnabled = true;
		configSwitch(SELECTED_LAYER_PARAM, 0.f, 2.f, 0.f, "Selected layer", {"Layer 1", "Layer 2", "Both"});

		configParam(PART_LEVEL_PARAM, 0.f, 1.f, 0.8f, "Selected part level", "%", 0.f, 100.f);
		configParam(PART_PAN_PARAM, -1.f, 1.f, 0.f, "Selected part pan");
		configParam(PART_RESONATOR_SEND_PARAM, 0.f, 1.f, 0.f, "Selected part resonator send", "%", 0.f, 100.f);
		configParam(PART_BIT_REDUCTION_PARAM, 0.f, 1.f, 0.f, "Selected part bit reduction", "%", 0.f, 100.f);
		configParam(PART_WAVE_FOLD_PARAM, 0.f, 1.f, 0.f, "Selected part wave fold", "%", 0.f, 100.f);
		configParam(PART_DRIVE_PARAM, 0.f, 1.f, 0.f, "Selected part drive", "%", 0.f, 100.f);
		configSwitch(SELECTED_PART_MUTE_PARAM, 0.f, 1.f, 0.f, "Selected part mute", {"Off", "On"});
		configSwitch(SELECTED_PART_SOLO_PARAM, 0.f, 1.f, 0.f, "Selected part solo", {"Off", "On"});

		configSwitch(LAYER_SOURCE_PARAM, 0.f, 4.f, 0.f, "Selected layer source", {"Sine", "Saw", "HPF noise", "LPF noise", "BPF noise"});
		configParam(LAYER_PITCH_PARAM, -48.f, 48.f, 0.f, "Selected layer pitch", " semitones");
		configParam(LAYER_LEVEL_PARAM, 0.f, 1.f, 1.f, "Selected layer level", "%", 0.f, 100.f);

		configSwitch(PITCH_MOD_SOURCE_PARAM, 0.f, 3.f, 0.f, "Selected layer pitch mod source", {"Rise envelope", "Fall envelope", "Sine", "Random"});
		configParam(PITCH_MOD_AMOUNT_PARAM, -48.f, 48.f, 0.f, "Selected layer pitch mod amount", " semitones");
		configParam(PITCH_MOD_RATE_PARAM, 0.1f, 50.f, 4.f, "Selected layer pitch mod rate", " Hz");

		configSwitch(AMP_ENV_TYPE_PARAM, 0.f, 2.f, 0.f, "Selected layer amp envelope type", {"Linear AR", "Exponential AR", "Multi-peak AR"});
		configParam(AMP_ATTACK_PARAM, 0.f, 2.f, 0.005f, "Selected layer amp attack", " s");
		configParam(AMP_RELEASE_PARAM, 0.005f, 5.f, 0.2f, "Selected layer amp release", " s");

		configSwitch(RESONATOR_MODE_PARAM, 0.f, 1.f, 0.f, "Resonator mode", {"Tube", "Strings"});
		configParam(RESONATOR_DECAY_PARAM, 0.f, 0.99f, 0.5f, "Resonator decay", "%", 0.f, 100.f);
		configParam(RESONATOR_BODY_PARAM, 0.f, 1.f, 0.5f, "Resonator body", "%", 0.f, 100.f);
		configParam(RESONATOR_TUNE_PARAM, -24.f, 24.f, 0.f, "Resonator tune", " semitones");

		configParam(SATURATION_PARAM, 0.f, 1.f, 0.f, "Master saturation", "%", 0.f, 100.f);
		configParam(COMPRESSOR_PARAM, 0.f, 1.f, 0.f, "Master compressor", "%", 0.f, 100.f);
		configParam(MIX_LEVEL_PARAM, 0.f, 2.f, 1.f, "Master mix level", "%", 0.f, 100.f);
		configSwitch(PART_OUTPUT_MODE_PARAM, 0.f, 1.f, 0.f, "Part outputs mode", {"Pre master (dry)", "Post saturation and compressor"});

		static const std::vector<std::string> cvDestLabels = {
			"None",
			"Selected part level",
			"Selected part pan",
			"Selected layer source selection",
			"Selected layer pitch",
			"Selected layer level",
			"Selected layer amp attack",
			"Selected layer amp release",
			"Selected part bit reduction",
			"Selected part wave fold",
			"Selected part drive",
			"Selected layer pitch mod amount",
			"Selected layer pitch mod rate",
			"Resonator tune (global)",
			"Resonator decay (global)",
			"Resonator body (global)",
			"Master saturation (global)",
			"Master compressor (global)"
		};
		for (int i = 0; i < 4; i++) {
			configSwitch(CV_MOD1_DEST_PARAM + i * 2, 0.f, (float)(cvDestLabels.size() - 1), 0.f, string::f("CV Mod %d destination", i + 1), cvDestLabels);
			paramQuantities[CV_MOD1_DEST_PARAM + i * 2]->snapEnabled = true;
			configParam(CV_MOD1_AMOUNT_PARAM + i * 2, -1.f, 1.f, 0.f, string::f("CV Mod %d amount", i + 1), "%", 0.f, 100.f);
			configInput(CV_MOD_INPUT + i, string::f("CV Mod %d input", i + 1));
		}

		for (int i = 0; i < 6; i++) {
			configInput(PART_TRIGGER_INPUT + i, string::f("Part %d trigger input", i + 1));
			configInput(PART_VOCT_INPUT + i, string::f("Part %d V/Oct input", i + 1));
			configInput(PART_MUTE_CV_INPUT + i, string::f("Part %d mute CV input", i + 1));
			configOutput(PART_OUTPUT + i, string::f("Part %d output", i + 1));
		}
		configOutput(MIX_LEFT_OUTPUT, "Mix left output");
		configOutput(MIX_RIGHT_OUTPUT, "Mix right output");
		configOutput(POLY_OUTPUT, "Polyphonic output");
		outputs[POLY_OUTPUT].setChannels(6);

		initDelayBuffers(48000.f);
		initDefaultPatches();
		lastSelectedPart = -1;
		lastSelectedLayer = -1;
		loadedFromJson.store(false);
		editorInitialized = false;
	}

	void initDelayBuffers(float sampleRate) {
		int size = std::max(2048, (int)std::ceil(sampleRate / 10.f) + 4); // down to ~10 Hz
		for (int i = 0; i < 6; i++) {
			if ((int)eng[i].delay.size() != size) {
				eng[i].delay.assign(size, 0.f);
				eng[i].delayPos = 0;
				eng[i].delayLp = 0.f;
			}
		}
	}

	void initDefaultPatches() {
		for (int p = 0; p < 6; p++) {
			parts[p] = PartState();
			parts[p].layers[1].level = 0.4f;
			parts[p].layers[0].release = 0.18f;
			parts[p].layers[1].release = 0.12f;
		}
		// Part 1: kick-ish
		parts[0].layers[0].source = 0; parts[0].layers[0].pitch = -24.f; parts[0].layers[0].modSource = 1; parts[0].layers[0].modAmount = 24.f; parts[0].layers[0].modRate = 8.f; parts[0].layers[0].envType = 1; parts[0].layers[0].attack = 0.001f; parts[0].layers[0].release = 0.35f;
		parts[0].layers[1].source = 2; parts[0].layers[1].pitch = -12.f; parts[0].layers[1].level = 0.15f; parts[0].layers[1].modSource = 1; parts[0].layers[1].modAmount = 12.f; parts[0].layers[1].release = 0.05f;
		parts[0].drive = 0.1f;
		// Part 2: snare-ish
		parts[1].layers[0].source = 0; parts[1].layers[0].pitch = -5.f; parts[1].layers[0].modSource = 1; parts[1].layers[0].modAmount = 12.f; parts[1].layers[0].release = 0.18f;
		parts[1].layers[1].source = 3; parts[1].layers[1].pitch = 0.f; parts[1].layers[1].level = 0.6f; parts[1].layers[1].release = 0.22f;
		parts[1].bitReduction = 0.05f;
		// Part 3: clap/perc noise
		parts[2].layers[0].source = 4; parts[2].layers[0].pitch = 0.f; parts[2].layers[0].envType = 2; parts[2].layers[0].attack = 0.001f; parts[2].layers[0].release = 0.18f;
		parts[2].layers[1].source = 2; parts[2].layers[1].level = 0.3f; parts[2].layers[1].release = 0.08f;
		// Part 4: tom-ish
		parts[3].layers[0].source = 0; parts[3].layers[0].pitch = -10.f; parts[3].layers[0].modSource = 1; parts[3].layers[0].modAmount = 10.f; parts[3].layers[0].release = 0.28f;
		parts[3].layers[1].source = 1; parts[3].layers[1].pitch = -10.f; parts[3].layers[1].level = 0.2f; parts[3].layers[1].release = 0.12f;
		// Part 5: hat-ish
		parts[4].layers[0].source = 2; parts[4].layers[0].pitch = 12.f; parts[4].layers[0].release = 0.06f; parts[4].layers[0].envType = 1;
		parts[4].layers[1].source = 4; parts[4].layers[1].pitch = 19.f; parts[4].layers[1].level = 0.5f; parts[4].layers[1].release = 0.08f;
		parts[4].bitReduction = 0.15f; parts[4].drive = 0.1f;
		// Part 6: metallic/resonant
		parts[5].layers[0].source = 1; parts[5].layers[0].pitch = 7.f; parts[5].layers[0].release = 0.25f;
		parts[5].layers[1].source = 0; parts[5].layers[1].pitch = 19.f; parts[5].layers[1].level = 0.5f; parts[5].layers[1].release = 0.35f;
		parts[5].resonatorSend = 0.5f; parts[5].waveFold = 0.15f;
		copyPartsToBacking();
	}

	int selectedPartIndex() {
		return clamp((int) std::round(params[SELECTED_PART_PARAM].getValue()) - 1, 0, 5);
	}
	int selectedLayerMode() {
		return clamp((int) std::round(params[SELECTED_LAYER_PARAM].getValue()), 0, 2); // 0=L1,1=L2,2=Both
	}

	void snapshotParams() {
		for (int i = 0; i < PARAMS_LEN; i++) lastParamSnapshot[i] = params[i].getValue();
	}

	void syncParamsFromState() {
		int p = selectedPartIndex();
		int lm = selectedLayerMode();
		int l = (lm == 1) ? 1 : 0; // for Both, show layer 1
		PartState& ps = parts[p];
		LayerState& ls = ps.layers[l];
		params[PART_LEVEL_PARAM].setValue(ps.level);
		params[PART_PAN_PARAM].setValue(ps.pan);
		params[PART_RESONATOR_SEND_PARAM].setValue(ps.resonatorSend);
		params[PART_BIT_REDUCTION_PARAM].setValue(ps.bitReduction);
		params[PART_WAVE_FOLD_PARAM].setValue(ps.waveFold);
		params[PART_DRIVE_PARAM].setValue(ps.drive);
		params[SELECTED_PART_MUTE_PARAM].setValue(ps.muted ? 1.f : 0.f);
		params[SELECTED_PART_SOLO_PARAM].setValue(ps.soloed ? 1.f : 0.f);

		params[LAYER_SOURCE_PARAM].setValue((float)ls.source);
		params[LAYER_PITCH_PARAM].setValue(ls.pitch);
		params[LAYER_LEVEL_PARAM].setValue(ls.level);
		params[PITCH_MOD_SOURCE_PARAM].setValue((float)ls.modSource);
		params[PITCH_MOD_AMOUNT_PARAM].setValue(ls.modAmount);
		params[PITCH_MOD_RATE_PARAM].setValue(ls.modRate);
		params[AMP_ENV_TYPE_PARAM].setValue((float)ls.envType);
		params[AMP_ATTACK_PARAM].setValue(ls.attack);
		params[AMP_RELEASE_PARAM].setValue(ls.release);
		snapshotParams();
		lastSelectedPart = p;
		lastSelectedLayer = lm;
	}

	bool editorParamChanged(int id) {
		return std::fabs(params[id].getValue() - lastParamSnapshot[id]) > 0.0001f;
	}

	void applyEditorToState() {
		int p = selectedPartIndex();
		int lm = selectedLayerMode();
		PartState& ps = parts[p];
		if (editorParamChanged(PART_LEVEL_PARAM)) { ps.level = params[PART_LEVEL_PARAM].getValue(); setPartField(p, PF_LEVEL, ps.level); }
		if (editorParamChanged(PART_PAN_PARAM)) { ps.pan = params[PART_PAN_PARAM].getValue(); setPartField(p, PF_PAN, ps.pan); }
		if (editorParamChanged(PART_RESONATOR_SEND_PARAM)) { ps.resonatorSend = params[PART_RESONATOR_SEND_PARAM].getValue(); setPartField(p, PF_RES_SEND, ps.resonatorSend); }
		if (editorParamChanged(PART_BIT_REDUCTION_PARAM)) { ps.bitReduction = params[PART_BIT_REDUCTION_PARAM].getValue(); setPartField(p, PF_BIT, ps.bitReduction); }
		if (editorParamChanged(PART_WAVE_FOLD_PARAM)) { ps.waveFold = params[PART_WAVE_FOLD_PARAM].getValue(); setPartField(p, PF_FOLD, ps.waveFold); }
		if (editorParamChanged(PART_DRIVE_PARAM)) { ps.drive = params[PART_DRIVE_PARAM].getValue(); setPartField(p, PF_DRIVE, ps.drive); }
		if (editorParamChanged(SELECTED_PART_MUTE_PARAM)) { ps.muted = params[SELECTED_PART_MUTE_PARAM].getValue() > 0.5f; params[partMuteStoreParamId(p)].setValue(ps.muted ? 1.f : 0.f); }
		if (editorParamChanged(SELECTED_PART_SOLO_PARAM)) { ps.soloed = params[SELECTED_PART_SOLO_PARAM].getValue() > 0.5f; params[partSoloStoreParamId(p)].setValue(ps.soloed ? 1.f : 0.f); }

		auto applyLayer = [&](int li, LayerState& ls) {
			if (editorParamChanged(LAYER_SOURCE_PARAM)) { ls.source = (int) std::round(params[LAYER_SOURCE_PARAM].getValue()); setLayerField(p, li, LF_SOURCE, (float)ls.source); }
			if (editorParamChanged(LAYER_PITCH_PARAM)) { ls.pitch = params[LAYER_PITCH_PARAM].getValue(); setLayerField(p, li, LF_PITCH, ls.pitch); }
			if (editorParamChanged(LAYER_LEVEL_PARAM)) { ls.level = params[LAYER_LEVEL_PARAM].getValue(); setLayerField(p, li, LF_LEVEL, ls.level); }
			if (editorParamChanged(PITCH_MOD_SOURCE_PARAM)) { ls.modSource = (int) std::round(params[PITCH_MOD_SOURCE_PARAM].getValue()); setLayerField(p, li, LF_MOD_SOURCE, (float)ls.modSource); }
			if (editorParamChanged(PITCH_MOD_AMOUNT_PARAM)) { ls.modAmount = params[PITCH_MOD_AMOUNT_PARAM].getValue(); setLayerField(p, li, LF_MOD_AMOUNT, ls.modAmount); }
			if (editorParamChanged(PITCH_MOD_RATE_PARAM)) { ls.modRate = params[PITCH_MOD_RATE_PARAM].getValue(); setLayerField(p, li, LF_MOD_RATE, ls.modRate); }
			if (editorParamChanged(AMP_ENV_TYPE_PARAM)) { ls.envType = (int) std::round(params[AMP_ENV_TYPE_PARAM].getValue()); setLayerField(p, li, LF_ENV_TYPE, (float)ls.envType); }
			if (editorParamChanged(AMP_ATTACK_PARAM)) { ls.attack = params[AMP_ATTACK_PARAM].getValue(); setLayerField(p, li, LF_ATTACK, ls.attack); }
			if (editorParamChanged(AMP_RELEASE_PARAM)) { ls.release = params[AMP_RELEASE_PARAM].getValue(); setLayerField(p, li, LF_RELEASE, ls.release); }
		};

		if (lm == 0 || lm == 2) applyLayer(0, ps.layers[0]);
		if (lm == 1 || lm == 2) applyLayer(1, ps.layers[1]);
	}

	// --- DSP helpers ---
	static float noiseWhite() {
		return random::uniform() * 2.f - 1.f;
	}

	static float oscSine(float phase) {
		return std::sin(2.f * float(M_PI) * phase);
	}
	static float polyBlep(float t, float dt) {
		// t in [0,1), dt = freq/sampleRate
		if (dt <= 0.f) return 0.f;
		if (t < dt) {
			t /= dt;
			return t + t - t * t - 1.f;
		}
		if (t > 1.f - dt) {
			t = (t - 1.f) / dt;
			return t * t + t + t + 1.f;
		}
		return 0.f;
	}

	static float oscSaw(float phase, float freq, float sampleRate) {
		float dt = freq / sampleRate;
		float saw = 2.f * phase - 1.f;
		saw -= polyBlep(phase, dt);
		return saw;
	}

	float processNoise(LayerEngine& le, int source, float sampleRate) {
		float n = noiseWhite();
		// simple one-pole filters for drum-noise flavors
		float lpCut = clampf(3000.f / sampleRate, 0.001f, 0.99f);
		float hpCut = clampf(1200.f / sampleRate, 0.001f, 0.99f);
		le.noiseLP += lpCut * (n - le.noiseLP);
		float hp = n - le.noiseLP;
		le.noiseHP += hpCut * (hp - le.noiseHP);
		float hpOut = hp - le.noiseHP;
		// bandpass-ish (simple resonant-ish average)
		float bpCut = clampf(1800.f / sampleRate, 0.001f, 0.99f);
		le.noiseBP += bpCut * (hpOut - le.noiseBP);
		if (source == 2) return hpOut;
		if (source == 3) return le.noiseLP;
		return (le.noiseBP - le.noiseLP * 0.2f) * 1.8f; // BPF-ish
	}

	static float foldWave(float x, float amount) {
		if (amount <= 0.001f) return x;
		float drive = 1.f + amount * 6.f;
		float y = x * drive;
		// triangle fold into [-1, 1]
		y = 4.f * (std::fabs(0.25f * y + 0.25f - std::floor(0.25f * y + 0.25f + 0.5f)) - 0.25f);
		// y is in [-1,1] after fold; blend by amount
		return x * (1.f - amount) + clampf(y, -1.f, 1.f) * amount;
	}

	static float bitReduce(float x, float amount) {
		if (amount <= 0.001f) return x;
		// 0 = clean, 1 = very crushed
		float steps = std::max(2.f, std::round((1.f - amount) * 48.f + 2.f));
		float y = std::round(x * steps) / steps;
		return x * (1.f - amount) + y * amount;
	}

	static float applyDrive(float x, float amount) {
		if (amount <= 0.001f) return x;
		float g = 1.f + amount * 20.f;
		return std::tanh(x * g);
	}

	static float ampEnvValue(LayerEngine& le, const LayerState& ls, float dt, bool triggered) {
		if (triggered) {
			le.env = std::max(le.env, 0.0001f);
			le.releasing = false;
			le.envPhase = 0.f;
			le.gate = true;
			// for attack from zero-ish on retrigger keep a bit of punch
			if (le.env < 0.001f) le.env = 0.f;
		}
		float attack = std::max(0.0005f, ls.attack);
		float release = std::max(0.005f, ls.release);
		if (le.gate && !le.releasing) {
			// attack phase
			if (ls.envType == 1) {
				// exponential-ish rise
				le.env += (1.f - le.env) * (1.f - std::exp(-dt / (attack * 0.3f + 0.0001f)));
				if (le.env > 0.999f) { le.env = 1.f; le.releasing = true; }
			} else if (ls.envType == 2) {
				// multi-peak AR: a few decaying peaks over release window
				le.envPhase += dt;
				float t = le.envPhase;
				float a = std::min(1.f, t / attack);
				float decay = std::exp(-t / (release * 0.4f + 0.001f));
				float peaks = 0.5f + 0.5f * std::sin(2.f * float(M_PI) * (8.f / std::max(0.05f, release)) * t);
				le.env = clampf(a * decay * (0.6f + 0.4f * peaks), 0.f, 1.f);
				if (t > release) { le.env = 0.f; le.releasing = false; le.gate = false; }
			} else {
				// linear
				le.env += dt / attack;
				if (le.env >= 1.f) { le.env = 1.f; le.releasing = true; }
			}
		} else if (le.releasing || (le.gate && le.env > 0.f && ls.envType != 2)) {
			if (ls.envType == 1) {
				le.env += (0.f - le.env) * (1.f - std::exp(-dt / (release * 0.25f + 0.0001f)));
				if (le.env < 0.0005f) { le.env = 0.f; le.gate = false; le.releasing = false; }
			} else {
				le.env -= dt / release;
				if (le.env <= 0.f) { le.env = 0.f; le.gate = false; le.releasing = false; }
			}
		}
		return clampf(le.env, 0.f, 1.f);
	}

	float pitchModSemitones(LayerEngine& le, const LayerState& ls, float dt, bool triggered) {
		if (triggered) {
			le.modPhase = 0.f;
			le.randomValue = random::uniform() * 2.f - 1.f;
		}
		le.modPhase += dt;
		float amt = ls.modAmount;
		float rate = std::max(0.1f, ls.modRate);
		switch (ls.modSource) {
			case 0: { // rise envelope
				float t = clampf(le.modPhase * rate, 0.f, 1.f);
				return amt * t;
			}
			case 1: { // fall envelope
				float t = clampf(le.modPhase * rate, 0.f, 1.f);
				return amt * (1.f - t);
			}
			case 2: // sine
				return amt * std::sin(2.f * float(M_PI) * rate * le.modPhase);
			case 3: default: // random (held per trigger)
				return amt * le.randomValue;
		}
	}

	float resonatorProcess(PartEngine& pe, float input, float sampleRate, float freq, float decay, float body, int mode) {
		int minD = 8;
		int maxD = (int)pe.delay.size() - 2;
		int d = clamp((int) std::round(sampleRate / std::max(20.f, freq)), minD, maxD);
		int readPos = pe.delayPos - d;
		while (readPos < 0) readPos += (int)pe.delay.size();
		float delayed = pe.delay[readPos];
		// body = damping (higher body = brighter / less damping)
		float damp = clampf(0.02f + (1.f - body) * 0.7f, 0.01f, 0.99f);
		pe.delayLp += damp * (delayed - pe.delayLp);
		float fb = pe.delayLp;
		if (mode == 1) {
			// Strings: invert for Karplus-Strong-ish
			fb = -pe.delayLp;
		}
		float out = delayed;
		float fbGain = clampf(decay, 0.f, 0.998f);
		float write = input + fb * fbGain;
		pe.delay[pe.delayPos] = clampf(write, -5.f, 5.f);
		pe.delayPos++;
		if (pe.delayPos >= (int)pe.delay.size()) pe.delayPos = 0;
		return out;
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override {
		initDelayBuffers(e.sampleRate);
	}

	void onReset() override {
		Module::onReset();
		initDefaultPatches();
		for (int i = 0; i < 6; i++) {
			std::vector<float> oldDelay = eng[i].delay;
			eng[i] = PartEngine();
			eng[i].delay = oldDelay;
			std::fill(eng[i].delay.begin(), eng[i].delay.end(), 0.f);
		}
		lastSelectedPart = -1;
		lastSelectedLayer = -1;
		loadedFromJson.store(false);
		editorInitialized = false;
	}

	void onRandomize(const RandomizeEvent& e) override {
		(void)e;
		// Keep randomize simple/safe: reset to defaults rather than unpredictable full-state randomization.
		onReset();
	}

	enum CvDest {
		CV_DEST_NONE = 0,
		CV_DEST_PART_LEVEL,
		CV_DEST_PART_PAN,
		CV_DEST_LAYER_SOURCE,
		CV_DEST_LAYER_PITCH,
		CV_DEST_LAYER_LEVEL,
		CV_DEST_AMP_ATTACK,
		CV_DEST_AMP_RELEASE,
		CV_DEST_BIT_REDUCTION,
		CV_DEST_WAVE_FOLD,
		CV_DEST_DRIVE,
		CV_DEST_PITCH_MOD_AMOUNT,
		CV_DEST_PITCH_MOD_RATE,
		CV_DEST_RESONATOR_TUNE,
		CV_DEST_RESONATOR_DECAY,
		CV_DEST_RESONATOR_BODY,
		CV_DEST_SATURATION,
		CV_DEST_COMPRESSOR
	};

	struct CvModResult {
		PartState part;
		float resonatorTune = 0.f;
		float resonatorDecay = 0.5f;
		float resonatorBody = 0.5f;
		float saturation = 0.f;
		float compressor = 0.f;
	};

	CvModResult computeCvMods(int pIndex, int layerMode) {
		CvModResult r;
		r.part = parts[pIndex];
		r.resonatorTune = params[RESONATOR_TUNE_PARAM].getValue();
		r.resonatorDecay = params[RESONATOR_DECAY_PARAM].getValue();
		r.resonatorBody = params[RESONATOR_BODY_PARAM].getValue();
		r.saturation = params[SATURATION_PARAM].getValue();
		r.compressor = params[COMPRESSOR_PARAM].getValue();

		// apply part/global once
		for (int m = 0; m < 4; m++) {
			int dest = (int)std::round(params[CV_MOD1_DEST_PARAM + m * 2].getValue());
			float amount = params[CV_MOD1_AMOUNT_PARAM + m * 2].getValue();
			if (dest == CV_DEST_NONE || std::fabs(amount) < 0.0001f) continue;
			float cv = clampf(inputs[CV_MOD_INPUT + m].getVoltage() / 10.f, -1.f, 1.f) * amount;
			switch (dest) {
				case CV_DEST_PART_LEVEL: r.part.level = clampf(r.part.level + cv, 0.f, 1.f); break;
				case CV_DEST_PART_PAN: r.part.pan = clampf(r.part.pan + cv, -1.f, 1.f); break;
				case CV_DEST_BIT_REDUCTION: r.part.bitReduction = clampf(r.part.bitReduction + cv, 0.f, 1.f); break;
				case CV_DEST_WAVE_FOLD: r.part.waveFold = clampf(r.part.waveFold + cv, 0.f, 1.f); break;
				case CV_DEST_DRIVE: r.part.drive = clampf(r.part.drive + cv, 0.f, 1.f); break;
				case CV_DEST_RESONATOR_TUNE: r.resonatorTune = clampf(r.resonatorTune + cv * 24.f, -24.f, 24.f); break;
				case CV_DEST_RESONATOR_DECAY: r.resonatorDecay = clampf(r.resonatorDecay + cv, 0.f, 0.99f); break;
				case CV_DEST_RESONATOR_BODY: r.resonatorBody = clampf(r.resonatorBody + cv, 0.f, 1.f); break;
				case CV_DEST_SATURATION: r.saturation = clampf(r.saturation + cv, 0.f, 1.f); break;
				case CV_DEST_COMPRESSOR: r.compressor = clampf(r.compressor + cv, 0.f, 1.f); break;
				default: break;
			}
		}
		// apply layer-specific per selected layer(s)
		auto applyLayerOnly = [&](int li) {
			LayerState& ls = r.part.layers[li];
			for (int m = 0; m < 4; m++) {
				int dest = (int)std::round(params[CV_MOD1_DEST_PARAM + m * 2].getValue());
				float amount = params[CV_MOD1_AMOUNT_PARAM + m * 2].getValue();
				if (dest == CV_DEST_NONE || std::fabs(amount) < 0.0001f) continue;
				float cv = clampf(inputs[CV_MOD_INPUT + m].getVoltage() / 10.f, -1.f, 1.f) * amount;
				switch (dest) {
					case CV_DEST_LAYER_SOURCE: {
						float base = (float)ls.source / 4.f;
						ls.source = clamp((int)std::round(clampf(base + cv, 0.f, 1.f) * 4.f), 0, 4);
						break;
					}
					case CV_DEST_LAYER_PITCH: ls.pitch = clampf(ls.pitch + cv * 48.f, -48.f, 48.f); break;
					case CV_DEST_LAYER_LEVEL: ls.level = clampf(ls.level + cv, 0.f, 1.f); break;
					case CV_DEST_AMP_ATTACK: ls.attack = clampf(ls.attack + cv * 2.f, 0.f, 2.f); break;
					case CV_DEST_AMP_RELEASE: ls.release = clampf(ls.release + cv * 5.f, 0.005f, 5.f); break;
					case CV_DEST_PITCH_MOD_AMOUNT: ls.modAmount = clampf(ls.modAmount + cv * 48.f, -48.f, 48.f); break;
					case CV_DEST_PITCH_MOD_RATE: ls.modRate = clampf(ls.modRate + cv * 50.f, 0.1f, 50.f); break;
					default: break;
				}
			}
		};
		if (layerMode == 2) { applyLayerOnly(0); applyLayerOnly(1); }
		else applyLayerOnly(layerMode == 1 ? 1 : 0);
		return r;
	}

	void process(const ProcessArgs& args) override {
		if ((int)eng[0].delay.size() < (int)std::ceil(args.sampleRate / 10.f) + 4) {
			initDelayBuffers(args.sampleRate);
		}
		// Handle selection changes / editor sync
		int sp = selectedPartIndex();
		int sl = selectedLayerMode();
		if (sp != lastSelectedPart || sl != lastSelectedLayer) {
			// Selection changed or first sync after load/reset.
			if (lastSelectedPart == -1) {
				if (loadedFromJson) {
					// JSON data was loaded by dataFromJson() - trust it and refresh backing.
					copyPartsToBacking();
					loadedFromJson.store(false);
				} else {
					copyBackingToParts();
				}
			}
			syncParamsFromState();
			editorInitialized = true;
		} else {
			// Apply editor edits to internal state.
			applyEditorToState();
			snapshotParams();
			editorInitialized = true;
		}

		CvModResult cvMod = computeCvMods(sp, sl);

		bool anySolo = false;
		for (int p = 0; p < 6; p++)
			if (parts[p].soloed) anySolo = true;

		float mixL = 0.f;
		float mixR = 0.f;
		float partPre[6] = {};

		for (int p = 0; p < 6; p++) {
			PartState ps = (p == sp) ? cvMod.part : parts[p];
			PartEngine& pe = eng[p];

			bool trig = pe.trig.process(inputs[PART_TRIGGER_INPUT + p].getVoltage(), 0.1f, 2.f);
			if (trig) {
				pe.velocity = clampf(inputs[PART_TRIGGER_INPUT + p].getVoltage() / 10.f, 0.05f, 1.f);
			}
			float voct = inputs[PART_VOCT_INPUT + p].getVoltage();
			float baseFreqFromVoct = dsp::FREQ_C4 * std::pow(2.f, voct); // full melodic tracking, 0V=C4

			float partOut = 0.f;
			for (int l = 0; l < 2; l++) {
				LayerState& ls = ps.layers[l];
				LayerEngine& le = pe.layers[l];

				float mod = pitchModSemitones(le, ls, args.sampleTime, trig);
				float semis = ls.pitch + mod;
				float freq = baseFreqFromVoct * std::pow(2.f, semis / 12.f);
				freq = clampf(freq, 10.f, args.sampleRate * 0.45f);

				float env = ampEnvValue(le, ls, args.sampleTime, trig);
				float sig = 0.f;
				if (ls.source == 0) {
					le.phase += freq * args.sampleTime;
					le.phase -= std::floor(le.phase);
					sig = oscSine(le.phase);
				} else if (ls.source == 1) {
					le.phase += freq * args.sampleTime;
					le.phase -= std::floor(le.phase);
					sig = oscSaw(le.phase, freq, args.sampleRate);
				} else {
					sig = processNoise(le, ls.source, args.sampleRate);
				}

				partOut += sig * env * clampf(ls.level, 0.f, 1.f);
			}

			// per-part shaping
			partOut = bitReduce(partOut, ps.bitReduction);
			partOut = foldWave(partOut, ps.waveFold);
			partOut = applyDrive(partOut, ps.drive);
			partOut *= clampf(ps.level, 0.f, 1.f) * pe.velocity;

			// resonator (waveguide-style delay feedback)
			float resSend = clampf(ps.resonatorSend, 0.f, 1.f);
			if (resSend > 0.0001f) {
				float tune = cvMod.resonatorTune;
				float resFreq = baseFreqFromVoct * std::pow(2.f, tune / 12.f);
				resFreq = clampf(resFreq, 20.f, 10000.f);
				int mode = (int) std::round(params[RESONATOR_MODE_PARAM].getValue());
				float decay = clampf(cvMod.resonatorDecay, 0.f, 0.995f);
				float body = clampf(cvMod.resonatorBody, 0.f, 1.f);
				float res = resonatorProcess(pe, partOut, args.sampleRate, resFreq, decay, body, mode);
				if (!std::isfinite(res)) res = 0.f;
				// blend resonator in (more obvious at high send)
				partOut = partOut * (1.f - resSend) + res * resSend;
			}

			{
				bool cvMuted = inputs[PART_MUTE_CV_INPUT + p].getVoltage() >= 1.f;
				bool audible = !parts[p].muted && !cvMuted && (!anySolo || parts[p].soloed);
				if (!audible) partOut = 0.f;
			}

			if (!std::isfinite(partOut)) partOut = 0.f;
			partOut = clampf(partOut, -5.f, 5.f);
			partPre[p] = partOut;

			float pan = clampf(ps.pan, -1.f, 1.f);
			float lGain = std::cos((pan + 1.f) * float(M_PI) * 0.25f);
			float rGain = std::sin((pan + 1.f) * float(M_PI) * 0.25f);
			mixL += partOut * lGain;
			mixR += partOut * rGain;
		}

		auto processMaster = [&](float x) -> float {
			float y = x;
			float sat = clampf(cvMod.saturation, 0.f, 1.f);
			if (sat > 0.0001f) {
				float drive = 1.f + sat * 10.f;
				float wet = std::tanh(y * drive);
				float norm = std::tanh(drive);
				if (norm > 0.0001f) wet /= norm;
				float wetMix = 0.4f + sat * 0.6f;
				y = y * (1.f - wetMix) + wet * wetMix;
			}
			float comp = clampf(cvMod.compressor, 0.f, 1.f);
			if (comp > 0.0001f) {
				float thresh = 1.2f - comp * 0.9f;
				float ratio = 1.f + comp * 10.f;
				float ax = std::fabs(y);
				if (ax <= thresh) {
					y = y * (1.f + comp * 0.8f);
				} else {
					float over = ax - thresh;
					float compressed = thresh + over / ratio;
					float makeup = 1.f + comp * 1.2f;
					y = (y < 0.f ? -1.f : 1.f) * compressed * makeup;
				}
			}
			return clampf(y, -10.f, 10.f);
		};

		float mixLevel = clampf(params[MIX_LEVEL_PARAM].getValue(), 0.f, 2.f);
		float mixLOut = processMaster(mixL) * mixLevel;
		float mixROut = processMaster(mixR) * mixLevel;
		mixLOut = clampf(mixLOut * 5.f, -10.f, 10.f);
		mixROut = clampf(mixROut * 5.f, -10.f, 10.f);
		outputs[MIX_LEFT_OUTPUT].setVoltage(mixLOut);
		outputs[MIX_RIGHT_OUTPUT].setVoltage(mixROut);

		bool postMasterParts = params[PART_OUTPUT_MODE_PARAM].getValue() > 0.5f;
		for (int p = 0; p < 6; p++) {
			float out = partPre[p];
			if (postMasterParts) out = processMaster(out) * mixLevel;
			out = clampf(out * 5.f, -10.f, 10.f);
			outputs[PART_OUTPUT + p].setVoltage(out);
			outputs[POLY_OUTPUT].setVoltage(out, p);
		}
	}

	json_t* dataToJson() override {
		if (editorInitialized) {
			// Capture any pending editor edits before saving.
			// This avoids losing edits when save happens before process() applies them.
			const_cast<DigiDreamDrums*>(this)->applyEditorToState();
		}
		json_t* rootJ = json_object();
		json_t* partsJ = json_array();
		for (int p = 0; p < 6; p++) {
			json_t* pJ = json_object();
			json_object_set_new(pJ, "level", json_real(parts[p].level));
			json_object_set_new(pJ, "pan", json_real(parts[p].pan));
			json_object_set_new(pJ, "resonatorSend", json_real(parts[p].resonatorSend));
			json_object_set_new(pJ, "bitReduction", json_real(parts[p].bitReduction));
			json_object_set_new(pJ, "waveFold", json_real(parts[p].waveFold));
			json_object_set_new(pJ, "drive", json_real(parts[p].drive));
			json_object_set_new(pJ, "muted", json_boolean(parts[p].muted));
			json_object_set_new(pJ, "soloed", json_boolean(parts[p].soloed));
			json_t* layersJ = json_array();
			for (int l = 0; l < 2; l++) {
				const LayerState& ls = parts[p].layers[l];
				json_t* lJ = json_object();
				json_object_set_new(lJ, "source", json_integer(ls.source));
				json_object_set_new(lJ, "pitch", json_real(ls.pitch));
				json_object_set_new(lJ, "level", json_real(ls.level));
				json_object_set_new(lJ, "modSource", json_integer(ls.modSource));
				json_object_set_new(lJ, "modAmount", json_real(ls.modAmount));
				json_object_set_new(lJ, "modRate", json_real(ls.modRate));
				json_object_set_new(lJ, "envType", json_integer(ls.envType));
				json_object_set_new(lJ, "attack", json_real(ls.attack));
				json_object_set_new(lJ, "release", json_real(ls.release));
				json_array_append_new(layersJ, lJ);
			}
			json_object_set_new(pJ, "layers", layersJ);
			json_array_append_new(partsJ, pJ);
		}
		json_object_set_new(rootJ, "parts", partsJ);
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ) return;
		json_t* partsJ = json_object_get(rootJ, "parts");
		if (partsJ && json_is_array(partsJ)) {
			for (int p = 0; p < 6 && p < (int)json_array_size(partsJ); p++) {
				json_t* pJ = json_array_get(partsJ, p);
				if (!pJ) continue;
				auto getf = [&](const char* k, float def) {
					json_t* v = json_object_get(pJ, k); return v ? (float)json_number_value(v) : def;
				};
				parts[p].level = clampf(getf("level", parts[p].level), 0.f, 1.f);
				parts[p].pan = clampf(getf("pan", parts[p].pan), -1.f, 1.f);
				parts[p].resonatorSend = clampf(getf("resonatorSend", parts[p].resonatorSend), 0.f, 1.f);
				parts[p].bitReduction = clampf(getf("bitReduction", parts[p].bitReduction), 0.f, 1.f);
				parts[p].waveFold = clampf(getf("waveFold", parts[p].waveFold), 0.f, 1.f);
				parts[p].drive = clampf(getf("drive", parts[p].drive), 0.f, 1.f);
				{
					json_t* mv = json_object_get(pJ, "muted");
					if (mv && json_is_boolean(mv)) parts[p].muted = json_boolean_value(mv);
					json_t* sv = json_object_get(pJ, "soloed");
					if (sv && json_is_boolean(sv)) parts[p].soloed = json_boolean_value(sv);
				}
				json_t* layersJ = json_object_get(pJ, "layers");
				if (layersJ && json_is_array(layersJ)) {
					for (int l = 0; l < 2 && l < (int)json_array_size(layersJ); l++) {
						json_t* lJ = json_array_get(layersJ, l);
						if (!lJ) continue;
						auto geti = [&](const char* k, int def) {
							json_t* v = json_object_get(lJ, k); return v ? (int)json_integer_value(v) : def;
						};
						auto getlf = [&](const char* k, float def) {
							json_t* v = json_object_get(lJ, k); return v ? (float)json_number_value(v) : def;
						};
						LayerState& ls = parts[p].layers[l];
						ls.source = clamp(geti("source", ls.source), 0, 4);
						ls.pitch = clampf(getlf("pitch", ls.pitch), -48.f, 48.f);
						ls.level = clampf(getlf("level", ls.level), 0.f, 1.f);
						ls.modSource = clamp(geti("modSource", ls.modSource), 0, 3);
						ls.modAmount = clampf(getlf("modAmount", ls.modAmount), -48.f, 48.f);
						ls.modRate = clampf(getlf("modRate", ls.modRate), 0.1f, 50.f);
						ls.envType = clamp(geti("envType", ls.envType), 0, 2);
						ls.attack = clampf(getlf("attack", ls.attack), 0.f, 2.f);
						ls.release = clampf(getlf("release", ls.release), 0.005f, 5.f);
					}
				}
			}
		}
		copyPartsToBacking();
		// Don't sync immediately here; Rack may still be restoring param values.
		// Invalidate selection so process() syncs editor params from restored state.
		lastSelectedPart = -1;
		lastSelectedLayer = -1;
		loadedFromJson.store(false);
		editorInitialized = false;
	}
};

struct ReadOnlyTextField : ui::TextField {
	std::string lockedText;
	void setLockedText(const std::string& s) {
		if (lockedText == s)
			return;
		lockedText = s;
		setText(s);
	}
	void step() override {
		if (text != lockedText)
			setText(lockedText);
		ui::TextField::step();
	}
	void onSelectText(const SelectTextEvent& e) override {
		(void) e;
	}

	// Read-only status display: never become Rack's selected widget, because
	// while a ui::TextField is selected RackAccess disables its keyboard
	// commands, including Command+Enter for the module menu.
	void onButton(const ButtonEvent& e) override {
		if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
			// Consuming with a NULL target makes EventState clear selectedWidget.
			e.consume(NULL);
			return;
		}
		if (e.button == GLFW_MOUSE_BUTTON_RIGHT && e.action == GLFW_PRESS) {
			// Right-clicking a read-only status display opens the module menu.
			if (ModuleWidget* mw = getAncestorOfType<ModuleWidget>()) {
				if (mw->module) {
					mw->createContextMenu();
					e.consume(this);
					return;
				}
			}
		}
		ui::TextField::onButton(e);
	}

	void onSelectKey(const SelectKeyEvent& e) override {
		// If this field was selected earlier, restore the module menu shortcut.
		bool menuKey = e.isKeyCommand(GLFW_KEY_ENTER, RACK_MOD_CTRL)
			|| e.isKeyCommand(GLFW_KEY_KP_ENTER, RACK_MOD_CTRL);
#if defined ARCH_MAC
		menuKey = menuKey || e.isKeyCommand(GLFW_KEY_ENTER, GLFW_MOD_CONTROL)
			|| e.isKeyCommand(GLFW_KEY_KP_ENTER, GLFW_MOD_CONTROL);
#endif
		if (e.action == GLFW_PRESS && menuKey) {
			APP->event->setSelectedWidget(NULL);
			if (ModuleWidget* mw = getAncestorOfType<ModuleWidget>())
				mw->createContextMenu();
			e.consume(this);
			return;
		}
		ui::TextField::onSelectKey(e);
	}
};


struct DigiDreamDrumsWidget : ModuleWidget {
	ReadOnlyTextField* statusField = NULL;
	struct PartClipboard {
		bool has = false;
		DigiDreamDrums::PartState part;
	};
	static PartClipboard& clipboard() {
		static PartClipboard c;
		return c;
	}

	void appendContextMenu(Menu* menu) override {
		DigiDreamDrums* m = dynamic_cast<DigiDreamDrums*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("digi dream drums"));
		menu->addChild(createMenuItem("Copy selected part", "", [=]() {
			clipboard().part = m->parts[m->selectedPartIndex()];
			clipboard().has = true;
		}));
		menu->addChild(createMenuItem("Cut selected part", "", [=]() {
			int p = m->selectedPartIndex();
			clipboard().part = m->parts[p];
			clipboard().has = true;
			m->parts[p] = DigiDreamDrums::PartState();
			m->parts[p].layers[0].pitch = (p == 0 ? -12.f : p == 1 ? -5.f : p == 2 ? 0.f : p == 3 ? 7.f : p == 4 ? 12.f : 19.f);
			m->parts[p].layers[1].pitch = m->parts[p].layers[0].pitch + 7.f;
			m->parts[p].layers[1].level = 0.5f;
			m->parts[p].layers[0].release = 0.15f + 0.05f * p;
			m->copyPartsToBacking();
			m->syncParamsFromState();
		}));
		menu->addChild(createMenuItem("Paste to selected part", "", [=]() {
			if (!clipboard().has) return;
			m->parts[m->selectedPartIndex()] = clipboard().part;
			m->copyPartsToBacking();
			m->syncParamsFromState();
		}));
		menu->addChild(createMenuItem("Reset selected part", "", [=]() {
			int p = m->selectedPartIndex();
			m->parts[p] = DigiDreamDrums::PartState();
			m->parts[p].layers[0].pitch = (p == 0 ? -12.f : p == 1 ? -5.f : p == 2 ? 0.f : p == 3 ? 7.f : p == 4 ? 12.f : 19.f);
			m->parts[p].layers[1].pitch = m->parts[p].layers[0].pitch + 7.f;
			m->parts[p].layers[1].level = 0.5f;
			m->parts[p].layers[0].release = 0.15f + 0.05f * p;
			m->copyPartsToBacking();
			m->syncParamsFromState();
		}));
		menu->addChild(createMenuItem("Reset all parts", "", [=]() {
			m->initDefaultPatches();
			m->syncParamsFromState();
		}));
	}

	DigiDreamDrumsWidget(DigiDreamDrums* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/DigiDreamDrums.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));

		float left = 18.f;
		float mid = 58.f;
		float right = 98.f;

		// Panel redesign (2026-12-12, Chunk 6): stacked horizontal bands,
		// creation order matches panel-position order. Editor block first
		// (selectors -> tabbable status -> part/layer/resonator details with
		// mute/solo inside the editor block), then per-part ports, CV mod
		// block, then master. Panel grew 380 -> 660px tall (SVG follows).

		// Selection group + status
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(left, 50.f), module, DigiDreamDrums::SELECTED_PART_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(mid, 50.f), module, DigiDreamDrums::SELECTED_LAYER_PARAM));
		statusField = createWidget<ReadOnlyTextField>(Vec(85.f, 39.f));
		statusField->box.size = Vec(140.f, 22.f);
		statusField->placeholder = "Selected part/layer";
		if (module) {
			int lm = module->selectedLayerMode();
			statusField->setLockedText(string::f("Part %d %s", module->selectedPartIndex() + 1, lm == 2 ? "Both layers" : (lm == 1 ? "Layer 2" : "Layer 1")));
		}
		addChild(statusField);

		// Part group
		addParam(createParamCentered<RoundBlackKnob>(Vec(left, 80.f), module, DigiDreamDrums::PART_LEVEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mid, 80.f), module, DigiDreamDrums::PART_PAN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(right, 80.f), module, DigiDreamDrums::PART_RESONATOR_SEND_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(left, 110.f), module, DigiDreamDrums::PART_BIT_REDUCTION_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mid, 110.f), module, DigiDreamDrums::PART_WAVE_FOLD_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(right, 110.f), module, DigiDreamDrums::PART_DRIVE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(138.f, 140.f), module, DigiDreamDrums::SELECTED_PART_MUTE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(178.f, 140.f), module, DigiDreamDrums::SELECTED_PART_SOLO_PARAM));

		// Layer source group
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(left, 170.f), module, DigiDreamDrums::LAYER_SOURCE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mid, 170.f), module, DigiDreamDrums::LAYER_PITCH_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(right, 170.f), module, DigiDreamDrums::LAYER_LEVEL_PARAM));

		// Pitch mod group
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(left, 200.f), module, DigiDreamDrums::PITCH_MOD_SOURCE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mid, 200.f), module, DigiDreamDrums::PITCH_MOD_AMOUNT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(right, 200.f), module, DigiDreamDrums::PITCH_MOD_RATE_PARAM));

		// Amp envelope group
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(left, 230.f), module, DigiDreamDrums::AMP_ENV_TYPE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mid, 230.f), module, DigiDreamDrums::AMP_ATTACK_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(right, 230.f), module, DigiDreamDrums::AMP_RELEASE_PARAM));

		// Global resonator group
		addParam(createParamCentered<CKSS>(Vec(left, 260.f), module, DigiDreamDrums::RESONATOR_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mid, 260.f), module, DigiDreamDrums::RESONATOR_DECAY_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(right, 260.f), module, DigiDreamDrums::RESONATOR_BODY_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(138.f, 260.f), module, DigiDreamDrums::RESONATOR_TUNE_PARAM));

		// Per-part inputs/outputs (contiguous per part: trigger, V/Oct, mute CV, output)
		for (int i = 0; i < 6; i++) {
			float y = 296.f + i * 26.f;
			addInput(createInputCentered<PJ301MPort>(Vec(30.f, y), module, DigiDreamDrums::PART_TRIGGER_INPUT + i));
			addInput(createInputCentered<PJ301MPort>(Vec(75.f, y), module, DigiDreamDrums::PART_VOCT_INPUT + i));
			addInput(createInputCentered<PJ301MPort>(Vec(120.f, y), module, DigiDreamDrums::PART_MUTE_CV_INPUT + i));
			addOutput(createOutputCentered<PJ301MPort>(Vec(165.f, y), module, DigiDreamDrums::PART_OUTPUT + i));
		}

		// CV mod group (4 slots): destination, amount, input
		for (int i = 0; i < 4; i++) {
			float y = 452.f + i * 28.f;
			addParam(createParamCentered<RoundBlackSnapKnob>(Vec(140.f, y), module, DigiDreamDrums::CV_MOD1_DEST_PARAM + i * 2));
			addParam(createParamCentered<RoundBlackKnob>(Vec(165.f, y), module, DigiDreamDrums::CV_MOD1_AMOUNT_PARAM + i * 2));
			addInput(createInputCentered<PJ301MPort>(Vec(190.f, y), module, DigiDreamDrums::CV_MOD_INPUT + i));
		}

		// Master/output group
		addParam(createParamCentered<RoundBlackKnob>(Vec(mid, 572.f), module, DigiDreamDrums::SATURATION_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(right, 572.f), module, DigiDreamDrums::COMPRESSOR_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(left, 602.f), module, DigiDreamDrums::MIX_LEVEL_PARAM));
		addParam(createParamCentered<CKSS>(Vec(mid, 602.f), module, DigiDreamDrums::PART_OUTPUT_MODE_PARAM));
		addOutput(createOutputCentered<PJ301MPort>(Vec(right - 10.f, 602.f), module, DigiDreamDrums::MIX_LEFT_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(right + 20.f, 602.f), module, DigiDreamDrums::MIX_RIGHT_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(150.f, 602.f), module, DigiDreamDrums::POLY_OUTPUT));
	}

	void step() override {
		ModuleWidget::step();
		if (statusField && module) {
			DigiDreamDrums* m = dynamic_cast<DigiDreamDrums*>(module);
			if (m) {
				int lm = m->selectedLayerMode();
				std::string s = string::f("Part %d %s", m->selectedPartIndex() + 1, lm == 2 ? "Both layers" : (lm == 1 ? "Layer 2" : "Layer 1"));
				if (s != statusField->lockedText)
					statusField->setLockedText(s);
			}
		}
	}
};

Model* modelDigiDreamDrums = createModel<DigiDreamDrums, DigiDreamDrumsWidget>("DigiDreamDrums");
