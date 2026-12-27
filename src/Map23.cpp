#include "plugin.hpp"
#include <osdialog.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <ctime>

namespace {

static std::string formatNoteNumber(int note) {
	static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	note = clamp(note, 0, 127);
	int octave = (note / 12) - 1;
	int nameIndex = note % 12;
	return string::f("Note %d (%s%d)", note, names[nameIndex], octave);
}

} // namespace

struct MidiNumberQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Module* m = module;
		if (!m)
			return ParamQuantity::getDisplayValueString();

		// Message type and number are on this module.
		int messageType = (int) std::round(m->params[1].getValue()); // placeholder, overridden below
		(void) messageType;
		return ParamQuantity::getDisplayValueString();
	}
};

static void map23Log(const std::string& msg) {
	INFO("%s", msg.c_str());
	// Also append to a dedicated debug log for easy scanning.
	std::string path = rack::asset::user("map23-debug.log");
	FILE* f = std::fopen(path.c_str(), "a");
	if (f) {
		std::time_t t = std::time(nullptr);
		std::tm tm{};
#if defined(_WIN32)
		localtime_s(&tm, &t);
#else
		localtime_r(&t, &tm);
#endif
		char buf[32];
		std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
		std::fprintf(f, "[%s] %s\n", buf, msg.c_str());
		std::fclose(f);
	}
}

struct Map23 : Module {
	enum ParamId {
		SLOT_PARAM,
		STATUS_PARAM,
		LEARN_MAPPING_PARAM,
		CONFIRM_MAPPING_PARAM,
		CLEAR_SLOT_MAPPING_PARAM,
		SLOT_ENABLED_PARAM,
		MESSAGE_TYPE_PARAM,
		MIDI_CHANNEL_PARAM,
		MIDI_NUMBER_PARAM,
		MIN_PARAM,
		MAX_PARAM,
		SLEW_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		INPUTS_LEN
	};
	enum OutputId {
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	static constexpr int SLOT_COUNT = 92;

	enum MessageType {
		MESSAGE_CC = 0,
		MESSAGE_NOTE = 1,
		MESSAGE_PITCH_BEND = 2,
		MESSAGE_14BIT_CC = 3,
		MESSAGE_NRPN = 4,
		MESSAGE_TYPE_LEN = 5
	};

	enum LearnState {
		LEARN_IDLE = 0,
		LEARN_TARGET = 1,
		LEARN_MIDI = 2
	};

	enum GroupLearnState {
		GROUP_IDLE = 0,
		GROUP_TARGET = 1,
		GROUP_MIDI = 2
	};

	struct SlotMapping {
		bool enabled = true;
		bool hasTarget = false;
		int64_t targetModuleId = -1;
		int targetParamId = -1;
		std::string targetModuleName;
		std::string targetParamName;
		MessageType messageType = MESSAGE_CC;
		int midiChannel = 0; // 0 = Omni, 1-16
		int midiNumber = 0;
		int midiNumber2 = 32; // used for 14-bit CC LSB or NRPN LSB
		float minValue = 0.f;
		float maxValue = 1.f;
		float slewMs = 0.f;
		int lastMidiValue = -1;
		float mappedValue = 0.f;
		float smoothedValue = 0.f;
		bool hasSmoothedValue = false;
		bool toggleState = false;
	};

	struct StagedMapping {
		int slotIndex = -1;
		SlotMapping mapping;
	};

	struct MidiNumberParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			Map23* m = dynamic_cast<Map23*>(module);
			if (!m)
				return ParamQuantity::getDisplayValueString();

			int value = (int) std::round(getValue());
			int type = (int) std::round(m->params[MESSAGE_TYPE_PARAM].getValue());
			switch (type) {
				case MESSAGE_CC:
					return string::f("CC %d", clamp(value, 0, 127));
				case MESSAGE_NOTE:
					return formatNoteNumber(clamp(value, 0, 127));
				case MESSAGE_PITCH_BEND:
					return "Not used";
				case MESSAGE_14BIT_CC:
					return string::f("14-bit CC MSB %d", clamp(value, 0, 31));
				case MESSAGE_NRPN:
					return string::f("NRPN %d", clamp(value, 0, 16383));
				default:
					return string::f("%d", value);
			}
		}

		void setDisplayValueString(std::string s) override {
			// Accept plain numbers for manual entry.
			// Strip common prefixes.
			auto stripPrefix = [&](const std::string& prefix) {
				if (string::startsWith(s, prefix))
					s = s.substr(prefix.size());
			};
			stripPrefix("CC ");
			stripPrefix("Note ");
			stripPrefix("NRPN ");
			stripPrefix("14-bit CC MSB ");
			// For note names like C4, fall back to default parser behavior by extracting number if present.
			try {
				size_t idx = 0;
				while (idx < s.size() && !std::isdigit((unsigned char) s[idx]) && s[idx] != '-')
					idx++;
				if (idx < s.size()) {
					float v = std::stof(s.substr(idx));
					setValue(v);
					return;
				}
			}
			catch (...) {
			}
			ParamQuantity::setDisplayValueString(s);
		}
	};

	struct MidiChannelParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue());
			if (v <= 0)
				return "Omni";
			return string::f("Channel %d", clamp(v, 1, 16));
		}
	};

	struct SlotParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Slot %d", clamp(v, 1, SLOT_COUNT));
		}
	};

	struct StatusParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			Map23* m = dynamic_cast<Map23*>(module);
			if (!m)
				return "Idle";
			return m->statusText;
		}
	};

	std::array<SlotMapping, SLOT_COUNT> slots;
	LearnState learnState = LEARN_IDLE;
	std::string statusText = "Idle";
	std::string mappedTargetText = "Empty";
	std::string lastMidiValueText = "None";

	static SlotMapping clipboardSlot;
	static bool clipboardHasData;

	// UI-thread undo support
	json_t* pendingUndoOld = nullptr;
	bool pendingUndoCommit = false;
	std::string pendingUndoName = "change map23 mapping";
	bool statusChangedForUI = false;
	bool focusStatusParamOnChange = false;

	int lastSelectedSlot = -1;
	dsp::SchmittTrigger learnTrigger;
	dsp::SchmittTrigger confirmTrigger;
	dsp::SchmittTrigger clearTrigger;

	bool hasPendingMidi = false;
	MessageType pendingMidiType = MESSAGE_CC;
	int pendingMidiChannel = 0;
	int pendingMidiNumber = 0;
	int pendingMidiValue = 0;
	int pendingMidiValue2 = -1;
	SlotMapping pendingOldSlot;
	bool hasPendingOldSlot = false;

	midi::InputQueue midiInput;
	int64_t lastTouchedModuleId = -1;
	int lastTouchedParamId = -1;
	std::vector<float> learnParamSnapshot;
	std::vector<int64_t> learnParamModuleIds;
	std::vector<int> learnParamIds;
	bool needsLearnSnapshot = false;

	// Group learn (staged batch)
	GroupLearnState groupLearnState = GROUP_IDLE;
	std::vector<StagedMapping> stagedMappings;
	int groupNextSlotIndex = 0;
	int groupCurrentSlotIndex = -1;
	SlotMapping groupPendingSlot;

	// 14-bit CC / NRPN detection helpers
	bool nrpnMsbSeen = false;
	bool nrpnLsbSeen = false;
	int nrpnMsb = 0;
	int nrpnLsb = 0;
	bool cc14MsbSeen[32] = {};
	uint8_t cc14MsbValue[32] = {};

	// Pending learn state for disambiguation
	bool pendingLearn = false;
	midi::Message pendingMsg;
	MessageType pendingType = MESSAGE_CC;
	int pendingChannel = 0;
	int pendingNumber = 0;
	int pendingValue = 0;
	int pendingValue2 = -1;
	int64_t pendingFrame = 0;

	// Runtime NRPN/14-bit tracking
	int runtimeNrpnMsb[16] = {};
	int runtimeNrpnLsb[16] = {};
	bool runtimeNrpnMsbSeen[16] = {};
	bool runtimeNrpnLsbSeen[16] = {};
	int runtimeNrpnDataMsb[16] = {};
	int runtimeNrpnDataLsb[16] = {};
	bool runtimeNrpnDataMsbSeen[16] = {};
	bool runtimeNrpnDataLsbSeen[16] = {};
	int runtimeCc14MsbValue[16][32] = {};
	bool runtimeCc14MsbSeen[16][32] = {};

	Map23() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		configParam<SlotParamQuantity>(SLOT_PARAM, 0.f, SLOT_COUNT - 1, 0.f, "Slot");
		paramQuantities[SLOT_PARAM]->snapEnabled = true;

		configButton<StatusParamQuantity>(STATUS_PARAM, "Status (read only)");

		configButton(LEARN_MAPPING_PARAM, "Learn mapping");
		configButton(CONFIRM_MAPPING_PARAM, "Confirm mapping");
		configButton(CLEAR_SLOT_MAPPING_PARAM, "Clear slot mapping");
		configSwitch(SLOT_ENABLED_PARAM, 0.f, 1.f, 1.f, "Slot enabled", {"Off", "On"});

		configSwitch(MESSAGE_TYPE_PARAM, 0.f, MESSAGE_TYPE_LEN - 1, 0.f, "Message type", {
			"CC",
			"Note",
			"Pitch Bend",
			"14-bit CC",
			"NRPN"
		});
		paramQuantities[MESSAGE_TYPE_PARAM]->snapEnabled = true;

		configParam<MidiChannelParamQuantity>(MIDI_CHANNEL_PARAM, 0.f, 16.f, 0.f, "MIDI channel");
		paramQuantities[MIDI_CHANNEL_PARAM]->snapEnabled = true;

		configParam<MidiNumberParamQuantity>(MIDI_NUMBER_PARAM, 0.f, 16383.f, 0.f, "MIDI number");
		paramQuantities[MIDI_NUMBER_PARAM]->snapEnabled = true;

		configParam(MIN_PARAM, 0.f, 1.f, 0.f, "Minimum", "%", 0.f, 100.f);
		configParam(MAX_PARAM, 0.f, 1.f, 1.f, "Maximum", "%", 0.f, 100.f);
		configParam(SLEW_PARAM, 0.f, 2.f, 0.f, "Slew", " ms", 0.f, 1000.f);

		// Initialize default slot state into params.
		syncParamsFromSelectedSlot();
		updateDisplayTexts();
	}

	int getSelectedSlotIndex() const {
		int slot = (int) std::round(params[SLOT_PARAM].value);
		return clamp(slot, 0, SLOT_COUNT - 1);
	}

	SlotMapping& getSelectedSlot() {
		return slots[getSelectedSlotIndex()];
	}

	const SlotMapping& getSelectedSlot() const {
		return slots[getSelectedSlotIndex()];
	}

	bool isSlotTargetMissing(const SlotMapping& slot) const {
		if (!slot.hasTarget)
			return false;
		if (!APP || !APP->engine)
			return false;
		Module* targetModule = APP->engine->getModule(slot.targetModuleId);
		if (!targetModule)
			return true;
		if (slot.targetParamId < 0 || slot.targetParamId >= (int) targetModule->params.size())
			return true;
		return false;
	}

	std::string getMappedTargetText() const {
		const SlotMapping& slot = getSelectedSlot();
		if (!slot.hasTarget)
			return "Empty";
		if (slot.targetModuleName.empty() || slot.targetParamName.empty())
			return "Missing target";
		std::string name = slot.targetModuleName + ": " + slot.targetParamName;
		if (isSlotTargetMissing(slot))
			return name + " (missing)";
		return name;
	}

	void setStatus(const std::string& text) {
		if (statusText != text) {
			statusText = text;
			statusChangedForUI = true;
			// Bump Status param value so RackAccess can announce value changes when focused.
			float v = params[STATUS_PARAM].getValue();
			v += 1.f;
			if (v > 31.f) v = 0.f;
			params[STATUS_PARAM].setValue(v);
		}
	}

	void beginUndoCapture(const std::string& name = "change map23 mapping") {
		if (pendingUndoOld)
			return; // already capturing
		pendingUndoOld = toJson();
		pendingUndoName = name;
		pendingUndoCommit = false;
	}

	void markUndoCommit() {
		if (pendingUndoOld)
			pendingUndoCommit = true;
	}

	void cancelUndoCapture() {
		if (pendingUndoOld) {
			json_decref(pendingUndoOld);
			pendingUndoOld = nullptr;
		}
		pendingUndoCommit = false;
	}

	void flushUndoCapture() {
		if (!pendingUndoOld)
			return;
		if (pendingUndoCommit && APP && APP->history) {
			json_t* newJ = toJson();
			// Only push if state actually changed.
			char* oldStr = json_dumps(pendingUndoOld, JSON_SORT_KEYS);
			char* newStr = json_dumps(newJ, JSON_SORT_KEYS);
			bool changed = !(oldStr && newStr && std::strcmp(oldStr, newStr) == 0);
			if (oldStr) free(oldStr);
			if (newStr) free(newStr);
			if (changed) {
				history::ModuleChange* h = new history::ModuleChange;
				h->moduleId = id;
				h->name = pendingUndoName;
				h->oldModuleJ = pendingUndoOld;
				h->newModuleJ = newJ;
				APP->history->push(h);
				pendingUndoOld = nullptr;
				pendingUndoCommit = false;
				return;
			}
			json_decref(newJ);
		}
		json_decref(pendingUndoOld);
		pendingUndoOld = nullptr;
		pendingUndoCommit = false;
	}

	void updateDisplayTexts() {
		mappedTargetText = getMappedTargetText();
	}

	int findNextEmptySlot(int startIndex) const {
		for (int i = 0; i < SLOT_COUNT; i++) {
			int idx = (startIndex + i) % SLOT_COUNT;
			if (!slots[idx].hasTarget)
				return idx;
		}
		return -1;
	}

	void cancelGroupLearn(const std::string& reason = "Group learn canceled") {
		if (groupLearnState == GROUP_IDLE && stagedMappings.empty())
			return;
		int staged = (int) stagedMappings.size();
		groupLearnState = GROUP_IDLE;
		groupCurrentSlotIndex = -1;
		groupPendingSlot = SlotMapping();
		stagedMappings.clear();
		needsLearnSnapshot = false;
		hasPendingMidi = false;
		hasPendingOldSlot = false;
		resetMidiDetectionState();
		cancelUndoCapture();
		if (staged > 0)
			setStatus(string::f("%s (%d staged mapping%s discarded).", reason.c_str(), staged, staged == 1 ? "" : "s"));
		else
			setStatus(reason);
		focusStatusParamOnChange = true;
		map23Log(string::f("[map23] Group learn canceled. staged=%d", staged));
	}

	void startGroupLearn() {
		if (learnState != LEARN_IDLE) {
			setStatus("Cancel normal learn first");
			focusStatusParamOnChange = true;
			return;
		}
		if (groupLearnState != GROUP_IDLE) {
			setStatus("Group learn already active");
			focusStatusParamOnChange = true;
			return;
		}
		int start = findNextEmptySlot(getSelectedSlotIndex());
		if (start < 0) {
			setStatus("Group learn: no empty slots available");
			focusStatusParamOnChange = true;
			return;
		}
		stagedMappings.clear();
		groupNextSlotIndex = start;
		groupCurrentSlotIndex = -1;
		groupPendingSlot = SlotMapping();
		groupLearnState = GROUP_TARGET;
		lastTouchedModuleId = -1;
		lastTouchedParamId = -1;
		needsLearnSnapshot = true;
		resetMidiDetectionState();
		setStatus(string::f("Group learn started. Touch target for Slot %d.", groupNextSlotIndex + 1));
		map23Log(string::f("[map23] Group learn started. slot=%d", groupNextSlotIndex + 1));
	}

	void saveGroupLearn() {
		if (groupLearnState == GROUP_IDLE && stagedMappings.empty()) {
			setStatus("No group learn active");
			focusStatusParamOnChange = true;
			return;
		}
		if (stagedMappings.empty()) {
			setStatus("Group learn: no staged mappings to save");
			focusStatusParamOnChange = true;
			return;
		}
		// One undo step for the whole batch.
		cancelUndoCapture();
		json_t* oldJ = toJson();

		for (const auto& staged : stagedMappings) {
			if (staged.slotIndex < 0 || staged.slotIndex >= SLOT_COUNT)
				continue;
			slots[staged.slotIndex] = staged.mapping;
		}
		int count = (int) stagedMappings.size();
		groupLearnState = GROUP_IDLE;
		groupCurrentSlotIndex = -1;
		groupPendingSlot = SlotMapping();
		stagedMappings.clear();
		needsLearnSnapshot = false;
		hasPendingMidi = false;
		hasPendingOldSlot = false;
		resetMidiDetectionState();

		json_t* newJ = toJson();
		if (APP && APP->history && oldJ && newJ) {
			history::ModuleChange* h = new history::ModuleChange;
			h->moduleId = id;
			h->name = "group learn mappings";
			h->oldModuleJ = oldJ;
			h->newModuleJ = newJ;
			APP->history->push(h);
		}
		else {
			if (oldJ) json_decref(oldJ);
			if (newJ) json_decref(newJ);
		}

		syncParamsFromSelectedSlot();
		updateDisplayTexts();
		setStatus(string::f("Group learn saved (%d mapping%s).", count, count == 1 ? "" : "s"));
		focusStatusParamOnChange = true;
		map23Log(string::f("[map23] Group learn saved. count=%d", count));
	}

	void cancelLearn() {
		if (hasPendingMidi && hasPendingOldSlot) {
			getSelectedSlot() = pendingOldSlot;
			syncParamsFromSelectedSlot();
			updateDisplayTexts();
		}
		learnState = LEARN_IDLE;
		needsLearnSnapshot = false;
		hasPendingMidi = false;
		hasPendingOldSlot = false;
		cancelUndoCapture();
		map23Log(string::f("[map23] Learn canceled. slot=%d", getSelectedSlotIndex() + 1));
		setStatus("Learn canceled");
		focusStatusParamOnChange = true;
	}

	void startLearn() {
		if (groupLearnState != GROUP_IDLE) {
			setStatus("Group learn active. Save or cancel group learn first");
			focusStatusParamOnChange = true;
			return;
		}
		if (learnState != LEARN_IDLE) {
			cancelLearn();
			return;
		}
		learnState = LEARN_TARGET;
		lastTouchedModuleId = -1;
		lastTouchedParamId = -1;
		resetMidiDetectionState();
		needsLearnSnapshot = true;
		hasPendingMidi = false;
		map23Log(string::f("[map23] Learn started. slot=%d midiDevice=%s", getSelectedSlotIndex() + 1, midiInput.getDeviceName(midiInput.deviceId).c_str()));
		setStatus("Listening for target parameter");
	}

	void resetMidiDetectionState() {
		nrpnMsbSeen = false;
		nrpnLsbSeen = false;
		nrpnMsb = 0;
		nrpnLsb = 0;
		std::memset(cc14MsbSeen, 0, sizeof(cc14MsbSeen));
		std::memset(cc14MsbValue, 0, sizeof(cc14MsbValue));
		pendingLearn = false;
		pendingFrame = 0;
		pendingValue2 = -1;
	}

	bool clearSelectedSlot() {
		beginUndoCapture("clear map23 slot");
		SlotMapping& slot = getSelectedSlot();
		slot = SlotMapping();
		syncParamsFromSelectedSlot();
		lastMidiValueText = "None";
		setStatus("Mapping cleared");
		updateDisplayTexts();
		markUndoCommit();
		return true;
	}

	bool clearAllSlots() {
		beginUndoCapture("clear all map23 slots");
		for (auto& slot : slots) {
			slot = SlotMapping();
		}
		learnState = LEARN_IDLE;
		syncParamsFromSelectedSlot();
		lastMidiValueText = "None";
		setStatus("All mappings cleared");
		updateDisplayTexts();
		markUndoCommit();
		return true;
	}

	void copySelectedSlot() {
		clipboardSlot = getSelectedSlot();
		clipboardHasData = true;
		setStatus("Slot copied");
	}

	bool pasteSelectedSlot() {
		if (!clipboardHasData) {
			setStatus("No slot copied");
			return false;
		}
		beginUndoCapture("paste map23 slot");
		SlotMapping& slot = getSelectedSlot();
		slot = clipboardSlot;
		syncParamsFromSelectedSlot();
		updateDisplayTexts();
		setStatus("Slot pasted");
		markUndoCommit();
		return true;
	}

	json_t* mappingsToJson() {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "format", json_string("map23-mappings"));
		json_object_set_new(rootJ, "formatVersion", json_integer(1));
		json_t* slotsJ = json_array();
		for (int i = 0; i < SLOT_COUNT; i++) {
			const SlotMapping& slot = slots[i];
			json_t* slotJ = json_object();
			json_object_set_new(slotJ, "slot", json_integer(i + 1));
			json_object_set_new(slotJ, "enabled", json_boolean(slot.enabled));
			json_object_set_new(slotJ, "hasTarget", json_boolean(slot.hasTarget));
			json_object_set_new(slotJ, "targetModuleId", json_integer((json_int_t) slot.targetModuleId));
			json_object_set_new(slotJ, "targetParamId", json_integer(slot.targetParamId));
			json_object_set_new(slotJ, "targetModuleName", json_string(slot.targetModuleName.c_str()));
			json_object_set_new(slotJ, "targetParamName", json_string(slot.targetParamName.c_str()));
			json_object_set_new(slotJ, "messageType", json_integer((int) slot.messageType));
			json_object_set_new(slotJ, "midiChannel", json_integer(slot.midiChannel));
			json_object_set_new(slotJ, "midiNumber", json_integer(slot.midiNumber));
			json_object_set_new(slotJ, "midiNumber2", json_integer(slot.midiNumber2));
			json_object_set_new(slotJ, "minValue", json_real(slot.minValue));
			json_object_set_new(slotJ, "maxValue", json_real(slot.maxValue));
			json_object_set_new(slotJ, "slewMs", json_real(slot.slewMs));
			json_array_append_new(slotsJ, slotJ);
		}
		json_object_set_new(rootJ, "slots", slotsJ);
		return rootJ;
	}

	bool mappingsFromJson(json_t* rootJ) {
		if (!rootJ || !json_is_object(rootJ))
			return false;
		json_t* formatJ = json_object_get(rootJ, "format");
		if (!formatJ || !json_is_string(formatJ) || std::string(json_string_value(formatJ)) != "map23-mappings")
			return false;
		json_t* slotsJ = json_object_get(rootJ, "slots");
		if (!slotsJ || !json_is_array(slotsJ))
			return false;

		std::array<SlotMapping, SLOT_COUNT> newSlots = slots;
		size_t slotCount = std::min((size_t) SLOT_COUNT, json_array_size(slotsJ));
		for (size_t i = 0; i < slotCount; i++) {
			json_t* slotJ = json_array_get(slotsJ, i);
			if (!slotJ || !json_is_object(slotJ))
				continue;
			SlotMapping& slot = newSlots[i];
			json_t* enabledJ = json_object_get(slotJ, "enabled");
			if (enabledJ) slot.enabled = json_boolean_value(enabledJ);
			json_t* hasTargetJ = json_object_get(slotJ, "hasTarget");
			if (hasTargetJ) slot.hasTarget = json_boolean_value(hasTargetJ);
			json_t* targetModuleIdJ = json_object_get(slotJ, "targetModuleId");
			if (targetModuleIdJ) slot.targetModuleId = (int64_t) json_integer_value(targetModuleIdJ);
			json_t* targetParamIdJ = json_object_get(slotJ, "targetParamId");
			if (targetParamIdJ) slot.targetParamId = (int) json_integer_value(targetParamIdJ);
			json_t* targetModuleNameJ = json_object_get(slotJ, "targetModuleName");
			if (targetModuleNameJ && json_is_string(targetModuleNameJ)) slot.targetModuleName = json_string_value(targetModuleNameJ);
			json_t* targetParamNameJ = json_object_get(slotJ, "targetParamName");
			if (targetParamNameJ && json_is_string(targetParamNameJ)) slot.targetParamName = json_string_value(targetParamNameJ);
			json_t* messageTypeJ = json_object_get(slotJ, "messageType");
			if (messageTypeJ) slot.messageType = (MessageType) clamp((int) json_integer_value(messageTypeJ), 0, MESSAGE_TYPE_LEN - 1);
			json_t* midiChannelJ = json_object_get(slotJ, "midiChannel");
			if (midiChannelJ) slot.midiChannel = clamp((int) json_integer_value(midiChannelJ), 0, 16);
			json_t* midiNumberJ = json_object_get(slotJ, "midiNumber");
			if (midiNumberJ) slot.midiNumber = clamp((int) json_integer_value(midiNumberJ), 0, 16383);
			json_t* midiNumber2J = json_object_get(slotJ, "midiNumber2");
			if (midiNumber2J) slot.midiNumber2 = clamp((int) json_integer_value(midiNumber2J), 0, 127);
			json_t* minValueJ = json_object_get(slotJ, "minValue");
			if (minValueJ) slot.minValue = clamp((float) json_real_value(minValueJ), 0.f, 1.f);
			json_t* maxValueJ = json_object_get(slotJ, "maxValue");
			if (maxValueJ) slot.maxValue = clamp((float) json_real_value(maxValueJ), 0.f, 1.f);
			json_t* slewMsJ = json_object_get(slotJ, "slewMs");
			if (slewMsJ) slot.slewMs = clamp((float) json_real_value(slewMsJ), 0.f, 2000.f);
		}

		slots = newSlots;
		syncParamsFromSelectedSlot();
		updateDisplayTexts();
		setStatus("Import completed");
		return true;
	}

	void exportMappingsDialog() {
		char* path = osdialog_file(OSDIALOG_SAVE, NULL, "map23-mappings.json", NULL);
		if (!path)
			return;
		json_t* rootJ = mappingsToJson();
		if (!rootJ) {
			std::free(path);
			setStatus("Export failed");
			return;
		}
		int rc = json_dump_file(rootJ, path, JSON_INDENT(2));
		json_decref(rootJ);
		std::free(path);
		setStatus(rc == 0 ? "Export completed" : "Export failed");
	}

	bool importMappingsDialog() {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path)
			return false;
		json_error_t error;
		json_t* rootJ = json_load_file(path, 0, &error);
		std::free(path);
		if (!rootJ) {
			setStatus("Import failed");
			return false;
		}
		beginUndoCapture("import map23 mappings");
		bool ok = mappingsFromJson(rootJ);
		json_decref(rootJ);
		if (!ok) {
			cancelUndoCapture();
			setStatus("Import failed");
			return false;
		}
		markUndoCommit();
		return true;
	}

	void syncParamsFromSelectedSlot() {
		const SlotMapping& slot = getSelectedSlot();
		params[SLOT_ENABLED_PARAM].setValue(slot.enabled ? 1.f : 0.f);
		params[MESSAGE_TYPE_PARAM].setValue((float) slot.messageType);
		params[MIDI_CHANNEL_PARAM].setValue((float) slot.midiChannel);
		params[MIDI_NUMBER_PARAM].setValue((float) slot.midiNumber);
		params[MIN_PARAM].setValue(slot.minValue);
		params[MAX_PARAM].setValue(slot.maxValue);
		params[SLEW_PARAM].setValue(slot.slewMs / 1000.f);
	}

	void syncSelectedSlotFromParams() {
		SlotMapping& slot = getSelectedSlot();
		slot.enabled = params[SLOT_ENABLED_PARAM].getValue() >= 0.5f;
		slot.messageType = (MessageType) clamp((int) std::round(params[MESSAGE_TYPE_PARAM].getValue()), 0, MESSAGE_TYPE_LEN - 1);
		slot.midiChannel = clamp((int) std::round(params[MIDI_CHANNEL_PARAM].getValue()), 0, 16);

		int maxNumber = 127;
		if (slot.messageType == MESSAGE_NRPN)
			maxNumber = 16383;
		else if (slot.messageType == MESSAGE_14BIT_CC)
			maxNumber = 31;
		else if (slot.messageType == MESSAGE_PITCH_BEND)
			maxNumber = 0;
		slot.midiNumber = clamp((int) std::round(params[MIDI_NUMBER_PARAM].getValue()), 0, maxNumber);

		slot.minValue = clamp(params[MIN_PARAM].getValue(), 0.f, 1.f);
		slot.maxValue = clamp(params[MAX_PARAM].getValue(), 0.f, 1.f);
		slot.slewMs = clamp(params[SLEW_PARAM].getValue(), 0.f, 2.f) * 1000.f;
	}

	void onSelectedSlotChanged() {
		syncParamsFromSelectedSlot();
		updateDisplayTexts();
		if (learnState != LEARN_IDLE) {
			// Keep learn simple and predictable: cancel if user changes slot.
			if (hasPendingMidi && hasPendingOldSlot) {
				getSelectedSlot() = pendingOldSlot;
				syncParamsFromSelectedSlot();
			}
			learnState = LEARN_IDLE;
			needsLearnSnapshot = false;
			hasPendingMidi = false;
			hasPendingOldSlot = false;
			cancelUndoCapture();
			setStatus("Idle");
		}
		else if (groupLearnState != GROUP_IDLE) {
			// Keep group learn active; selected slot is just the UI view.
			setStatus(groupLearnState == GROUP_TARGET
				? string::f("Group learn active. Touch target for Slot %d.", groupNextSlotIndex + 1)
				: string::f("Group learn active. Move MIDI for Slot %d.", groupCurrentSlotIndex + 1));
		}
		lastMidiValueText = "None";
	}

	bool isOwnParam(int64_t moduleId, int paramId) const {
		if (moduleId == this->id)
			return true;
		Module* m = APP ? APP->engine->getModule(moduleId) : NULL;
		if (m && m->model == modelMap23)
			return true;
		(void) paramId;
		return false;
	}

	void takeLearnParamSnapshot() {
		learnParamSnapshot.clear();
		learnParamModuleIds.clear();
		learnParamIds.clear();
		if (!APP || !APP->scene || !APP->scene->rack)
			return;
		for (ModuleWidget* mw : APP->scene->rack->getModules()) {
			Module* m = mw ? mw->module : NULL;
			if (!m || m->id == this->id)
				continue;
			for (size_t p = 0; p < m->params.size(); p++) {
				learnParamModuleIds.push_back(m->id);
				learnParamIds.push_back((int) p);
				learnParamSnapshot.push_back(m->params[p].getValue());
			}
		}
	}

	void captureTargetParam(Module* targetModule, int paramId) {
		if (!targetModule)
			return;
		if (isOwnParam(targetModule->id, paramId))
			return;
		if (paramId < 0 || paramId >= (int) targetModule->params.size())
			return;

		// Group learn target phase
		if (groupLearnState == GROUP_TARGET) {
			groupCurrentSlotIndex = groupNextSlotIndex;
			groupPendingSlot = SlotMapping();
			groupPendingSlot.hasTarget = true;
			groupPendingSlot.targetModuleId = targetModule->id;
			groupPendingSlot.targetParamId = paramId;
			groupPendingSlot.targetModuleName = targetModule->model ? targetModule->model->name : "Module";
			groupPendingSlot.targetParamName = targetModule->paramQuantities[paramId] ? targetModule->paramQuantities[paramId]->name : string::f("Param %d", paramId + 1);
			lastTouchedModuleId = targetModule->id;
			lastTouchedParamId = paramId;
			groupLearnState = GROUP_MIDI;
			resetMidiDetectionState();
			hasPendingMidi = false;
			map23Log(string::f("[map23] Group target captured. slot=%d module=%s param=%s", groupCurrentSlotIndex + 1, groupPendingSlot.targetModuleName.c_str(), groupPendingSlot.targetParamName.c_str()));
			if (midiInput.deviceId < 0)
				setStatus(string::f("Group learn: target captured (Slot %d). Move MIDI control (select MIDI device in module menu).", groupCurrentSlotIndex + 1));
			else
				setStatus(string::f("Group learn: target captured (Slot %d). Move MIDI control.", groupCurrentSlotIndex + 1));
			return;
		}

		SlotMapping& slot = getSelectedSlot();
		slot.hasTarget = true;
		slot.targetModuleId = targetModule->id;
		slot.targetParamId = paramId;
		slot.targetModuleName = targetModule->model ? targetModule->model->name : "Module";
		slot.targetParamName = targetModule->paramQuantities[paramId] ? targetModule->paramQuantities[paramId]->name : string::f("Param %d", paramId + 1);

		learnState = LEARN_MIDI;
		map23Log(string::f("[map23] Target captured. slot=%d module=%s param=%s midiDevice=%s", getSelectedSlotIndex() + 1, slot.targetModuleName.c_str(), slot.targetParamName.c_str(), midiInput.getDeviceName(midiInput.deviceId).c_str()));
		if (midiInput.deviceId < 0)
			setStatus("Listening for MIDI (select MIDI device in module menu)");
		else
			setStatus("Listening for MIDI");
		updateDisplayTexts();
	}

	void applyMidiToSelectedSlot(MessageType type, int channel, int number, int value, int value2 = -1) {
		// Group learn MIDI phase: stage immediately and auto-advance.
		if (groupLearnState == GROUP_MIDI) {
			SlotMapping staged = groupPendingSlot;
			staged.enabled = true;
			staged.messageType = type;
			staged.midiChannel = channel;
			staged.midiNumber = number;
			if (type == MESSAGE_14BIT_CC && value2 >= 0)
				staged.midiNumber2 = value2;
			staged.lastMidiValue = value;

			StagedMapping entry;
			entry.slotIndex = groupCurrentSlotIndex;
			entry.mapping = staged;
			stagedMappings.push_back(entry);

			lastMidiValueText = describeMidiValue(type, value);
			map23Log(string::f("[map23] Group MIDI staged. slot=%d type=%d channel=%d number=%d value=%d stagedCount=%d", groupCurrentSlotIndex + 1, (int) type, channel, number, value, (int) stagedMappings.size()));

			int next = findNextEmptySlot(groupCurrentSlotIndex + 1);
			// Also skip slots already staged in this batch.
			int guard = 0;
			while (next >= 0 && guard < SLOT_COUNT) {
				bool alreadyStaged = false;
				for (const auto& s : stagedMappings) {
					if (s.slotIndex == next) { alreadyStaged = true; break; }
				}
				if (!alreadyStaged && !slots[next].hasTarget)
					break;
				next = (next + 1) % SLOT_COUNT;
				guard++;
				if (guard >= SLOT_COUNT) { next = -1; break; }
			}

			if (next < 0) {
				groupLearnState = GROUP_IDLE;
				groupCurrentSlotIndex = -1;
				lastTouchedModuleId = -1;
				lastTouchedParamId = -1;
				setStatus(string::f("Group learn: staged %d mapping%s. No more empty slots. Choose Save group learn.", (int) stagedMappings.size(), stagedMappings.size() == 1 ? "" : "s"));
			}
			else {
				groupNextSlotIndex = next;
				groupCurrentSlotIndex = -1;
				groupLearnState = GROUP_TARGET;
				needsLearnSnapshot = true;
				lastTouchedModuleId = -1;
				lastTouchedParamId = -1;
				resetMidiDetectionState();
				setStatus(string::f("Group learn: staged %d mapping%s (Slot %d). Touch next target (Slot %d).", (int) stagedMappings.size(), stagedMappings.size() == 1 ? "" : "s", entry.slotIndex + 1, groupNextSlotIndex + 1));
			}
			focusStatusParamOnChange = true;
			return;
		}

		// Store pending capture and preview detected values. Confirm will finalize.
		if (!hasPendingMidi) {
			pendingOldSlot = getSelectedSlot();
			hasPendingOldSlot = true;
			beginUndoCapture("map MIDI to slot");
		}

		hasPendingMidi = true;
		pendingMidiType = type;
		pendingMidiChannel = channel;
		pendingMidiNumber = number;
		pendingMidiValue = value;
		pendingMidiValue2 = value2;

		SlotMapping& slot = getSelectedSlot();
		slot.messageType = type;
		slot.midiChannel = channel;
		slot.midiNumber = number;
		if (type == MESSAGE_14BIT_CC && value2 >= 0)
			slot.midiNumber2 = value2;
		slot.lastMidiValue = value;

		// Sync UI params to captured/detected values for immediate feedback.
		params[MESSAGE_TYPE_PARAM].setValue((float) slot.messageType);
		params[MIDI_CHANNEL_PARAM].setValue((float) slot.midiChannel);
		params[MIDI_NUMBER_PARAM].setValue((float) slot.midiNumber);

		lastMidiValueText = describeMidiValue(type, value);
		map23Log(string::f("[map23] MIDI captured (pending). slot=%d type=%d channel=%d number=%d value=%d", getSelectedSlotIndex() + 1, (int) type, channel, number, value));
		setStatus("MIDI captured. Press Confirm mapping to save");
		updateDisplayTexts();
	}

	void confirmPendingMapping() {
		if (!(learnState == LEARN_MIDI && hasPendingMidi)) {
			map23Log(string::f("[map23] Confirm pressed with no pending mapping. slot=%d learnState=%d", getSelectedSlotIndex() + 1, (int) learnState));
			setStatus("No pending MIDI mapping to confirm");
			focusStatusParamOnChange = true;
			return;
		}
		hasPendingMidi = false;
		hasPendingOldSlot = false;
		learnState = LEARN_IDLE;
		map23Log(string::f("[map23] Mapping confirmed. slot=%d type=%d channel=%d number=%d", getSelectedSlotIndex() + 1, (int) getSelectedSlot().messageType, getSelectedSlot().midiChannel, getSelectedSlot().midiNumber));
		setStatus("Mapped");
		focusStatusParamOnChange = true;
		updateDisplayTexts();
		markUndoCommit();
	}

	std::string describeMidiValue(MessageType type, int value) const {
		switch (type) {
			case MESSAGE_CC: return string::f("CC value %d", clamp(value, 0, 127));
			case MESSAGE_NOTE: return string::f("Note value %d", clamp(value, 0, 127));
			case MESSAGE_PITCH_BEND: return string::f("Pitch bend %d", value);
			case MESSAGE_14BIT_CC: return string::f("14-bit CC value %d", clamp(value, 0, 16383));
			case MESSAGE_NRPN: return string::f("NRPN value %d", clamp(value, 0, 16383));
			default: return string::f("Value %d", value);
		}
	}

	float normalizeMidiValue(const SlotMapping& slot, int value) const {
		float normalized = 0.f;
		switch (slot.messageType) {
			case MESSAGE_CC:
			case MESSAGE_NOTE:
				normalized = clamp((float) value / 127.f, 0.f, 1.f);
				break;
			case MESSAGE_PITCH_BEND:
				normalized = clamp(((float) value + 8192.f) / 16383.f, 0.f, 1.f);
				break;
			case MESSAGE_14BIT_CC:
			case MESSAGE_NRPN:
				normalized = clamp((float) value / 16383.f, 0.f, 1.f);
				break;
			default:
				normalized = 0.f;
				break;
		}
		return slot.minValue + normalized * (slot.maxValue - slot.minValue);
	}

	void commitPendingLearn() {
		if (!pendingLearn)
			return;
		applyMidiToSelectedSlot(pendingType, pendingChannel, pendingNumber, pendingValue, pendingValue2);
		pendingLearn = false;
	}

	void processMidiLearnMessage(const midi::Message& msg) {
		const uint8_t status = msg.getStatus();
		const uint8_t channel = msg.getChannel(); // 0-15
		const uint8_t data1 = msg.getNote();
		const uint8_t data2 = msg.getValue();
		map23Log(string::f("[map23] MIDI learn received. status=%02x ch=%d d1=%d d2=%d", status, (int) channel + 1, (int) data1, (int) data2));

		// If a previous MSB CC is pending and this is not its matching LSB, commit fallback CC first.
		if (pendingLearn) {
			bool isMatchingLsb = (status == 0xb && data1 >= 32 && data1 < 64 && cc14MsbSeen[data1 - 32] && ((int) channel + 1 == pendingChannel));
			if (!isMatchingLsb) {
				commitPendingLearn();
				if (!(learnState == LEARN_MIDI || groupLearnState == GROUP_MIDI))
					return;
			}
		}

		if (status == 0xb) {
			// Control Change
			uint8_t cc = data1;
			uint8_t ccValue = data2;

			// NRPN address messages
			if (cc == 99) {
				nrpnMsb = ccValue;
				nrpnMsbSeen = true;
				return;
			}
			if (cc == 98) {
				nrpnLsb = ccValue;
				nrpnLsbSeen = true;
				return;
			}
			if ((cc == 6 || cc == 38) && nrpnMsbSeen && nrpnLsbSeen) {
				int nrpnNumber = (nrpnMsb << 7) | nrpnLsb;
				int nrpnValue = (int) ccValue * 128; // simplified 14-bit-ish scaling from MSB
				applyMidiToSelectedSlot(MESSAGE_NRPN, (int) channel + 1, nrpnNumber, nrpnValue);
				return;
			}

			// 14-bit CC: LSB arrives for a previously seen MSB
			if (cc >= 32 && cc < 64) {
				int msbIndex = cc - 32;
				if (cc14MsbSeen[msbIndex]) {
					int value14 = ((int) cc14MsbValue[msbIndex] << 7) | (int) ccValue;
					applyMidiToSelectedSlot(MESSAGE_14BIT_CC, (int) channel + 1, msbIndex, value14, cc);
					return;
				}
				// No MSB seen; treat as plain CC.
				applyMidiToSelectedSlot(MESSAGE_CC, (int) channel + 1, cc, ccValue);
				return;
			}

			// 14-bit CC: MSB may be followed by LSB. Hold briefly.
			if (cc < 32) {
				cc14MsbSeen[cc] = true;
				cc14MsbValue[cc] = ccValue;
				pendingLearn = true;
				pendingType = MESSAGE_CC; // fallback if no LSB follows
				pendingChannel = (int) channel + 1;
				pendingNumber = cc;
				pendingValue = ccValue;
				pendingValue2 = -1;
				pendingFrame = argsFrame;
				return;
			}

			// Plain CC
			applyMidiToSelectedSlot(MESSAGE_CC, (int) channel + 1, cc, ccValue);
			return;
		}

		if (status == 0x9) {
			// Note on
			uint8_t velocity = data2;
			applyMidiToSelectedSlot(MESSAGE_NOTE, (int) channel + 1, data1, (velocity == 0) ? 0 : velocity);
			return;
		}

		if (status == 0x8) {
			// Note off
			applyMidiToSelectedSlot(MESSAGE_NOTE, (int) channel + 1, data1, 0);
			return;
		}

		if (status == 0xe) {
			// Pitch bend
			int lsb = data1;
			int msb = data2;
			int bend = ((msb << 7) | lsb) - 8192;
			applyMidiToSelectedSlot(MESSAGE_PITCH_BEND, (int) channel + 1, 0, bend);
			return;
		}
	}

		void processMidiLearn() {
		midi::Message msg;
		while (midiInput.tryPop(&msg, argsFrame)) {
			processMidiLearnMessage(msg);
			if (!(learnState == LEARN_MIDI || groupLearnState == GROUP_MIDI))
				break;
		}
	}

	void processMappedMidiMessage(const midi::Message& msg) {
		const uint8_t status = msg.getStatus();
		const uint8_t channel = msg.getChannel(); // 0-15
		const uint8_t data1 = msg.getNote();
		const uint8_t data2 = msg.getValue();

		// Track runtime NRPN address and 14-bit CC components per MIDI channel.
		if (status == 0xb) {
			if (data1 == 99) {
				runtimeNrpnMsb[channel] = data2;
				runtimeNrpnMsbSeen[channel] = true;
				runtimeNrpnDataMsbSeen[channel] = false;
				runtimeNrpnDataLsbSeen[channel] = false;
			}
			else if (data1 == 98) {
				runtimeNrpnLsb[channel] = data2;
				runtimeNrpnLsbSeen[channel] = true;
				runtimeNrpnDataMsbSeen[channel] = false;
				runtimeNrpnDataLsbSeen[channel] = false;
			}
			else if (data1 < 32) {
				runtimeCc14MsbSeen[channel][data1] = true;
				runtimeCc14MsbValue[channel][data1] = data2;
			}
		}

		for (int i = 0; i < SLOT_COUNT; i++) {
			SlotMapping& slot = slots[i];
			if (!slot.enabled || !slot.hasTarget)
				continue;
			if (slot.midiChannel != 0 && slot.midiChannel != (int) channel + 1)
				continue;

			bool matched = false;
			int value = 0;

			if (slot.messageType == MESSAGE_CC && status == 0xb && (int) data1 == slot.midiNumber) {
				matched = true;
				value = data2;
			}
			else if (slot.messageType == MESSAGE_NOTE && (status == 0x9 || status == 0x8) && (int) data1 == slot.midiNumber) {
				// Toggle on note-on (velocity > 0). Ignore note-off.
				if (status == 0x9 && data2 > 0) {
					slot.toggleState = !slot.toggleState;
					matched = true;
					value = slot.toggleState ? 127 : 0;
				}
				else {
					continue;
				}
			}
			else if (slot.messageType == MESSAGE_PITCH_BEND && status == 0xe) {
				matched = true;
				value = ((int) data2 << 7 | (int) data1) - 8192;
			}
			else if (slot.messageType == MESSAGE_14BIT_CC && status == 0xb) {
				int msbCc = slot.midiNumber;
				int lsbCc = msbCc + 32;
				if ((int) data1 == lsbCc && runtimeCc14MsbSeen[channel][msbCc]) {
					matched = true;
					value = ((int) runtimeCc14MsbValue[channel][msbCc] << 7) | (int) data2;
				}
				else if ((int) data1 == msbCc) {
					// MSB-only update; keep coarse value until LSB arrives.
					matched = true;
					value = ((int) data2 << 7);
				}
			}
			else if (slot.messageType == MESSAGE_NRPN && status == 0xb) {
				if (runtimeNrpnMsbSeen[channel] && runtimeNrpnLsbSeen[channel]) {
					int currentNrpn = ((int) runtimeNrpnMsb[channel] << 7) | (int) runtimeNrpnLsb[channel];
					if (currentNrpn == slot.midiNumber) {
						if (data1 == 6) {
							runtimeNrpnDataMsb[channel] = data2;
							runtimeNrpnDataMsbSeen[channel] = true;
							runtimeNrpnDataLsbSeen[channel] = false; // wait for possible LSB
							matched = true;
							value = ((int) runtimeNrpnDataMsb[channel] << 7) | (runtimeNrpnDataLsbSeen[channel] ? runtimeNrpnDataLsb[channel] : 0);
						}
						else if (data1 == 38) {
							runtimeNrpnDataLsb[channel] = data2;
							runtimeNrpnDataLsbSeen[channel] = true;
							matched = true;
							int msb = runtimeNrpnDataMsbSeen[channel] ? runtimeNrpnDataMsb[channel] : 0;
							value = ((int) msb << 7) | (int) runtimeNrpnDataLsb[channel];
						}
					}
				}
			}

			if (matched) {
				slot.lastMidiValue = value;
				slot.mappedValue = normalizeMidiValue(slot, value);
				slot.hasSmoothedValue = false; // will be smoothed in applyMappedValues
			}
		}
	}

	void processMappedMidi() {
		midi::Message msg;
		while (midiInput.tryPop(&msg, argsFrame)) {
			processMappedMidiMessage(msg);
		}
	}

	void applyMappedValues(float sampleTime) {
		for (int i = 0; i < SLOT_COUNT; i++) {
			SlotMapping& slot = slots[i];
			if (!slot.enabled || !slot.hasTarget)
				continue;
			if (slot.targetModuleId < 0)
				continue;

			Module* targetModule = APP ? APP->engine->getModule(slot.targetModuleId) : nullptr;
			if (!targetModule) {
				// Keep mapping but mark missing in display if selected.
				continue;
			}
			if (slot.targetParamId < 0 || slot.targetParamId >= (int) targetModule->params.size())
				continue;

			float targetValue = slot.mappedValue;
			if (slot.slewMs > 0.f) {
				if (!slot.hasSmoothedValue) {
					slot.smoothedValue = targetModule->params[slot.targetParamId].getValue();
					slot.hasSmoothedValue = true;
				}
				float slewSeconds = slot.slewMs / 1000.f;
				float lambda = slewSeconds > 0.f ? (1.f / slewSeconds) : 0.f;
				float alpha = clamp(sampleTime * lambda, 0.f, 1.f);
				slot.smoothedValue += (targetValue - slot.smoothedValue) * alpha;
				targetValue = slot.smoothedValue;
			}

			ParamQuantity* pq = targetModule->paramQuantities[slot.targetParamId];
			if (pq) {
				float scaled = pq->getMinValue() + targetValue * (pq->getMaxValue() - pq->getMinValue());
				pq->setValue(scaled);
			}
		}
	}

	int64_t argsFrame = 0;

	void processLearnTargetUI() {
		if (!(learnState == LEARN_TARGET || groupLearnState == GROUP_TARGET))
			return;
		if (!APP || !APP->scene || !APP->scene->rack)
			return;

		ParamWidget* touched = APP->scene->rack->getTouchedParam();
		if (touched && touched->getParamQuantity()) {
			ParamQuantity* pq = touched->getParamQuantity();
			if (pq && pq->module && !isOwnParam(pq->module->id, pq->paramId)) {
				int64_t moduleId = pq->module->id;
				int paramId = pq->paramId;
				if (moduleId != lastTouchedModuleId || paramId != lastTouchedParamId) {
					lastTouchedModuleId = moduleId;
					lastTouchedParamId = paramId;
					captureTargetParam(pq->module, paramId);
					return;
				}
			}
		}

		// Conservative fallback: if no touched param was captured, detect a single changed parameter.
		// This helps keyboard-driven workflows where touchedParam may not be set.
		if (!touched) {
			int changedCount = 0;
			int64_t changedModuleId = -1;
			int changedParamId = -1;
			Module* changedModule = nullptr;

			size_t snapshotIndex = 0;
			for (ModuleWidget* mw : APP->scene->rack->getModules()) {
				Module* m = mw ? mw->module : NULL;
				if (!m || m->id == this->id)
					continue;
				for (size_t p = 0; p < m->params.size(); p++) {
					float current = m->params[p].getValue();
					float baseline = (snapshotIndex < learnParamSnapshot.size()) ? learnParamSnapshot[snapshotIndex] : current;
					if (std::fabs(current - baseline) >= 0.001f) {
						changedCount++;
						changedModuleId = m->id;
						changedParamId = (int) p;
						changedModule = m;
						if (changedCount > 1)
							break;
					}
					snapshotIndex++;
				}
				if (changedCount > 1)
					break;
			}

			if (changedCount == 1 && changedModule && !isOwnParam(changedModuleId, changedParamId)) {
				if (changedModuleId != lastTouchedModuleId || changedParamId != lastTouchedParamId) {
					lastTouchedModuleId = changedModuleId;
					lastTouchedParamId = changedParamId;
					captureTargetParam(changedModule, changedParamId);
				}
			}
		}
	}

	void process(const ProcessArgs& args) override {
		argsFrame = args.frame;

		int selectedSlot = getSelectedSlotIndex();
		if (selectedSlot != lastSelectedSlot) {
			lastSelectedSlot = selectedSlot;
			onSelectedSlotChanged();
		}

		// Sync selected slot edits from visible params.
		syncSelectedSlotFromParams();

		// Handle button presses.
		if (learnTrigger.process(params[LEARN_MAPPING_PARAM].getValue() >= 0.5f)) {
			startLearn();
		}

		if (confirmTrigger.process(params[CONFIRM_MAPPING_PARAM].getValue() >= 0.5f)) {
			confirmPendingMapping();
		}

		if (clearTrigger.process(params[CLEAR_SLOT_MAPPING_PARAM].getValue() >= 0.5f)) {
			clearSelectedSlot();
		}

		// Target learn is handled in UI thread (widget step) to avoid engine-thread UI access.

		// MIDI.
		if (learnState == LEARN_MIDI || groupLearnState == GROUP_MIDI) {
			// Allow capture/re-capture while waiting for confirmation (normal) or staged capture (group).
			processMidiLearn();
		}
		else {
			processMappedMidi();
		}

		applyMappedValues(args.sampleTime);

		// Update last MIDI value display for selected slot.
		const SlotMapping& selected = getSelectedSlot();
		if (selected.lastMidiValue >= 0) {
			lastMidiValueText = describeMidiValue(selected.messageType, selected.lastMidiValue);
		}
		else if (learnState == LEARN_IDLE) {
			lastMidiValueText = "None";
		}

		// Missing target feedback for selected slot (do not override active learn states).
		if (learnState == LEARN_IDLE) {
			if (selected.hasTarget && isSlotTargetMissing(selected)) {
				setStatus("Missing target");
			}
		}

		updateDisplayTexts();
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "selectedSlot", json_integer(getSelectedSlotIndex()));
		json_object_set_new(rootJ, "statusText", json_string(statusText.c_str()));

		json_t* midiJ = midiInput.toJson();
		if (midiJ)
			json_object_set_new(rootJ, "midiInput", midiJ);

		json_t* slotsJ = json_array();
		for (int i = 0; i < SLOT_COUNT; i++) {
			const SlotMapping& slot = slots[i];
			json_t* slotJ = json_object();
			json_object_set_new(slotJ, "enabled", json_boolean(slot.enabled));
			json_object_set_new(slotJ, "hasTarget", json_boolean(slot.hasTarget));
			json_object_set_new(slotJ, "targetModuleId", json_integer((json_int_t) slot.targetModuleId));
			json_object_set_new(slotJ, "targetParamId", json_integer(slot.targetParamId));
			json_object_set_new(slotJ, "targetModuleName", json_string(slot.targetModuleName.c_str()));
			json_object_set_new(slotJ, "targetParamName", json_string(slot.targetParamName.c_str()));
			json_object_set_new(slotJ, "messageType", json_integer((int) slot.messageType));
			json_object_set_new(slotJ, "midiChannel", json_integer(slot.midiChannel));
			json_object_set_new(slotJ, "midiNumber", json_integer(slot.midiNumber));
			json_object_set_new(slotJ, "midiNumber2", json_integer(slot.midiNumber2));
			json_object_set_new(slotJ, "minValue", json_real(slot.minValue));
			json_object_set_new(slotJ, "maxValue", json_real(slot.maxValue));
			json_object_set_new(slotJ, "slewMs", json_real(slot.slewMs));
			json_array_append_new(slotsJ, slotJ);
		}
		json_object_set_new(rootJ, "slots", slotsJ);
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		for (auto& slot : slots) {
			slot = SlotMapping();
		}
		learnState = LEARN_IDLE;
		statusText = "Idle";
		lastMidiValueText = "None";
		resetMidiDetectionState();

		json_t* midiJ = json_object_get(rootJ, "midiInput");
		if (midiJ)
			midiInput.fromJson(midiJ);

		json_t* selectedSlotJ = json_object_get(rootJ, "selectedSlot");
		if (selectedSlotJ)
			params[SLOT_PARAM].setValue((float) clamp((int) json_integer_value(selectedSlotJ), 0, SLOT_COUNT - 1));

		json_t* slotsJ = json_object_get(rootJ, "slots");
		if (slotsJ && json_is_array(slotsJ)) {
			size_t slotCount = std::min((size_t) SLOT_COUNT, json_array_size(slotsJ));
			for (size_t i = 0; i < slotCount; i++) {
				json_t* slotJ = json_array_get(slotsJ, i);
				if (!slotJ || !json_is_object(slotJ))
					continue;
				SlotMapping& slot = slots[i];

				json_t* enabledJ = json_object_get(slotJ, "enabled");
				if (enabledJ) slot.enabled = json_boolean_value(enabledJ);
				json_t* hasTargetJ = json_object_get(slotJ, "hasTarget");
				if (hasTargetJ) slot.hasTarget = json_boolean_value(hasTargetJ);
				json_t* targetModuleIdJ = json_object_get(slotJ, "targetModuleId");
				if (targetModuleIdJ) slot.targetModuleId = (int64_t) json_integer_value(targetModuleIdJ);
				json_t* targetParamIdJ = json_object_get(slotJ, "targetParamId");
				if (targetParamIdJ) slot.targetParamId = (int) json_integer_value(targetParamIdJ);
				json_t* targetModuleNameJ = json_object_get(slotJ, "targetModuleName");
				if (targetModuleNameJ && json_is_string(targetModuleNameJ)) slot.targetModuleName = json_string_value(targetModuleNameJ);
				json_t* targetParamNameJ = json_object_get(slotJ, "targetParamName");
				if (targetParamNameJ && json_is_string(targetParamNameJ)) slot.targetParamName = json_string_value(targetParamNameJ);
				json_t* messageTypeJ = json_object_get(slotJ, "messageType");
				if (messageTypeJ) slot.messageType = (MessageType) clamp((int) json_integer_value(messageTypeJ), 0, MESSAGE_TYPE_LEN - 1);
				json_t* midiChannelJ = json_object_get(slotJ, "midiChannel");
				if (midiChannelJ) slot.midiChannel = clamp((int) json_integer_value(midiChannelJ), 0, 16);
				json_t* midiNumberJ = json_object_get(slotJ, "midiNumber");
				if (midiNumberJ) slot.midiNumber = clamp((int) json_integer_value(midiNumberJ), 0, 16383);
				json_t* midiNumber2J = json_object_get(slotJ, "midiNumber2");
				if (midiNumber2J) slot.midiNumber2 = clamp((int) json_integer_value(midiNumber2J), 0, 127);
				json_t* minValueJ = json_object_get(slotJ, "minValue");
				if (minValueJ) slot.minValue = clamp((float) json_real_value(minValueJ), 0.f, 1.f);
				json_t* maxValueJ = json_object_get(slotJ, "maxValue");
				if (maxValueJ) slot.maxValue = clamp((float) json_real_value(maxValueJ), 0.f, 1.f);
				json_t* slewMsJ = json_object_get(slotJ, "slewMs");
				if (slewMsJ) slot.slewMs = clamp((float) json_real_value(slewMsJ), 0.f, 2000.f);
			}
		}

		lastSelectedSlot = getSelectedSlotIndex();
		syncParamsFromSelectedSlot();
		updateDisplayTexts();
	}
};

Map23::SlotMapping Map23::clipboardSlot;
bool Map23::clipboardHasData = false;


struct Map23Display : LedDisplay {
	Map23* module = nullptr;
	std::string label;
	std::string* text = nullptr;

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1)
			return;

		nvgSave(args.vg);
		nvgScissor(args.vg, 0, 0, box.size.x, box.size.y);

		std::string labelText = label;
		std::string valueText = text ? *text : (module ? "" : "");

		nvgFillColor(args.vg, nvgRGB(0xf0, 0xf0, 0xf0));
		nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);

		std::shared_ptr<Font> font = APP ? APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf")) : nullptr;
		if (font) {
			nvgFontFaceId(args.vg, font->handle);
		}
		nvgFontSize(args.vg, 10.f);
		nvgText(args.vg, 4.f, 4.f, labelText.c_str(), NULL);

		nvgFontSize(args.vg, 12.f);
		nvgText(args.vg, 4.f, 18.f, valueText.c_str(), NULL);

		nvgResetScissor(args.vg);
		nvgRestore(args.vg);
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
		// Keep text in sync but don't trap keyboard navigation.
		if (text != lockedText)
			setText(lockedText);
		TextField::step();
	}

	void onSelectText(const SelectTextEvent& e) override {
		// Ignore text input without consuming navigation.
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



struct Map23Widget : ModuleWidget {
	ReadOnlyTextField* mappedTargetField = nullptr;
	ReadOnlyTextField* statusField = nullptr;
	ReadOnlyTextField* lastMidiValueField = nullptr;
	ParamWidget* statusParamWidget = nullptr;
	bool commandLWasHeld = false;
	bool commandLFocusLogged = false;
	static int64_t lastShortcutFrame;

	Map23Widget(Map23* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Map23.svg")));

		// Controls in logical top-to-bottom order for RackAccess.
		// Grouped sensibly: slot/navigation, status feedback, learn/clear actions, MIDI mapping settings, output range/smoothing.

		// Slot navigation group
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(18.f, 36.f)), module, Map23::SLOT_PARAM));
		statusParamWidget = createParamCentered<VCVButton>(mm2px(Vec(32.f, 36.f)), module, Map23::STATUS_PARAM);
		addParam(statusParamWidget);

		// Status feedback group (tabbable read-only text fields)
		mappedTargetField = createWidget<ReadOnlyTextField>(mm2px(Vec(44.f, 31.f)));
		mappedTargetField->box.size = mm2px(Vec(100.f, 8.f));
		mappedTargetField->setLockedText(module ? ("Mapped target: " + module->mappedTargetText) : "Mapped target: Empty");
		addChild(mappedTargetField);

		statusField = createWidget<ReadOnlyTextField>(mm2px(Vec(44.f, 44.f)));
		statusField->box.size = mm2px(Vec(100.f, 8.f));
		statusField->setLockedText(module ? ("Mapping status: " + module->statusText) : "Mapping status: Idle");
		addChild(statusField);

		lastMidiValueField = createWidget<ReadOnlyTextField>(mm2px(Vec(44.f, 57.f)));
		lastMidiValueField->box.size = mm2px(Vec(100.f, 8.f));
		lastMidiValueField->setLockedText(module ? ("Last MIDI value: " + module->lastMidiValueText) : "Last MIDI value: None");
		addChild(lastMidiValueField);

		// Learn/clear action group
		addParam(createParamCentered<VCVButton>(mm2px(Vec(18.f, 58.f)), module, Map23::LEARN_MAPPING_PARAM));
		addParam(createParamCentered<VCVButton>(mm2px(Vec(18.f, 68.f)), module, Map23::CONFIRM_MAPPING_PARAM));
		addParam(createParamCentered<VCVButton>(mm2px(Vec(18.f, 78.f)), module, Map23::CLEAR_SLOT_MAPPING_PARAM));
		addParam(createParamCentered<CKSS>(mm2px(Vec(18.f, 88.f)), module, Map23::SLOT_ENABLED_PARAM));

		// MIDI mapping settings group
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(18.f, 108.f)), module, Map23::MESSAGE_TYPE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(54.f, 108.f)), module, Map23::MIDI_CHANNEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(90.f, 108.f)), module, Map23::MIDI_NUMBER_PARAM));

		// Output range/smoothing group
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(54.f, 122.f)), module, Map23::MIN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(90.f, 122.f)), module, Map23::MAX_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(126.f, 122.f)), module, Map23::SLEW_PARAM));
	}

	void step() override {
		ModuleWidget::step();
		Map23* module = getModule<Map23>();
		if (!module)
			return;
		if (module->needsLearnSnapshot) {
			module->takeLearnParamSnapshot();
			module->needsLearnSnapshot = false;
		}
		module->processLearnTargetUI();
		module->flushUndoCapture();

		// Fallback shortcut polling (helps when key events are consumed by focused widgets).
		bool moduleHasFocus = false;
		if (APP && APP->event) {
			Widget* hovered = APP->event->hoveredWidget;
			Widget* selected = APP->event->selectedWidget;
			for (Widget* w = hovered; w; w = w->parent) {
				if (w == this) { moduleHasFocus = true; break; }
			}
			for (Widget* w = selected; w && !moduleHasFocus; w = w->parent) {
				if (w == this) { moduleHasFocus = true; break; }
			}
			// Also detect focus when a ParamWidget belongs to this module.
			if (!moduleHasFocus) {
				ParamWidget* pw = dynamic_cast<ParamWidget*>(selected);
				if (pw && pw->module == module) moduleHasFocus = true;
			}
			if (!moduleHasFocus) {
				ParamWidget* pw = dynamic_cast<ParamWidget*>(hovered);
				if (pw && pw->module == module) moduleHasFocus = true;
			}
			// Fallback: selected module widget is this map23.
			if (!moduleHasFocus) {
				ModuleWidget* mw = dynamic_cast<ModuleWidget*>(selected);
				if (mw && mw->module == module) moduleHasFocus = true;
			}
		}
		// Allow shortcut globally for this module instance (reliable in Rack/RackAccess).
		if (APP && APP->window && APP->window->win) {
			int keyState = glfwGetKey(APP->window->win, GLFW_KEY_1);
			bool cmdHeld =
				glfwGetKey(APP->window->win, GLFW_KEY_LEFT_SUPER) == GLFW_PRESS ||
				glfwGetKey(APP->window->win, GLFW_KEY_RIGHT_SUPER) == GLFW_PRESS ||
				glfwGetKey(APP->window->win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
				glfwGetKey(APP->window->win, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
			bool shiftHeld =
				glfwGetKey(APP->window->win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
				glfwGetKey(APP->window->win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
			bool comboHeld = (keyState == GLFW_PRESS) && cmdHeld && shiftHeld;
			if (comboHeld && !commandLWasHeld) {
				int64_t frame = APP && APP->engine ? APP->engine->getFrame() : 0;
				if (frame != lastShortcutFrame) {
					lastShortcutFrame = frame;
					map23Log(string::f("[map23] Command+Shift+1 shortcut triggered. moduleId=%lld slot=%d learnState=%d pending=%d", (long long) module->id, module->getSelectedSlotIndex() + 1, (int) module->learnState, module->hasPendingMidi ? 1 : 0));
					if (module->learnState == Map23::LEARN_MIDI && module->hasPendingMidi) {
						module->confirmPendingMapping();
					}
					else {
						module->startLearn();
					}
				}
			}
			commandLWasHeld = comboHeld;
		}

		if (mappedTargetField)
			mappedTargetField->setLockedText("Mapped target: " + module->mappedTargetText);
		if (statusField) {
			statusField->setLockedText("Mapping status: " + module->statusText);
			module->statusChangedForUI = false;
		}
		if (module->focusStatusParamOnChange) {
			if (statusParamWidget && APP && APP->event) {
				APP->event->setSelectedWidget(statusParamWidget);
			}
			module->focusStatusParamOnChange = false;
		}
		if (lastMidiValueField)
			lastMidiValueField->setLockedText("Last MIDI value: " + module->lastMidiValueText);
	}

	bool handleLearnShortcut(const event::Base& e, int key, int mods, int action) {
		(void) e;
		Map23* module = getModule<Map23>();
		if (!module)
			return false;
		if (action == GLFW_PRESS && (mods & RACK_MOD_CTRL) && (mods & GLFW_MOD_SHIFT) && key == GLFW_KEY_1) {
			if (module->learnState == Map23::LEARN_MIDI && module->hasPendingMidi) {
				module->confirmPendingMapping();
			}
			else {
				module->startLearn();
			}
			return true;
		}
		return false;
	}

	void onHoverKey(const event::HoverKey& e) override {
		if (handleLearnShortcut(e, e.key, e.mods, e.action)) {
			e.consume(this);
			return;
		}
		ModuleWidget::onHoverKey(e);
	}

	void onSelectKey(const event::SelectKey& e) override {
		if (handleLearnShortcut(e, e.key, e.mods, e.action)) {
			e.consume(this);
			return;
		}
		ModuleWidget::onSelectKey(e);
	}

	void appendContextMenu(Menu* menu) override {
		Map23* module = getModule<Map23>();
		if (!module)
			return;

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("MIDI setup"));
		appendMidiMenu(menu, &module->midiInput);

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Start/cancel learn mapping", "", [=]() {
			module->startLearn();
		}));
		menu->addChild(createMenuItem("Confirm pending mapping", "", [=]() {
			module->confirmPendingMapping();
			module->flushUndoCapture();
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Start group learn", "", [=]() {
			module->startGroupLearn();
		}));
		menu->addChild(createMenuItem("Save group learn", "", [=]() {
			module->saveGroupLearn();
		}));
		menu->addChild(createMenuItem("Cancel group learn", "", [=]() {
			module->cancelGroupLearn();
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Clear selected slot mapping", "", [=]() {
			module->clearSelectedSlot();
			module->flushUndoCapture();
		}));
		menu->addChild(createMenuItem("Copy selected slot mapping", "", [=]() {
			module->copySelectedSlot();
		}));
		menu->addChild(createMenuItem("Paste selected slot mapping", "", [=]() {
			module->pasteSelectedSlot();
			module->flushUndoCapture();
		}));
		menu->addChild(createMenuItem("Clear all slot mappings", "", [=]() {
			module->clearAllSlots();
			module->flushUndoCapture();
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Export mappings (JSON)...", "", [=]() {
			module->exportMappingsDialog();
		}));
		menu->addChild(createMenuItem("Import mappings (JSON)...", "", [=]() {
			module->importMappingsDialog();
			module->flushUndoCapture();
		}));
	}
};


int64_t Map23Widget::lastShortcutFrame = -100000;

Model* modelMap23 = createModel<Map23, Map23Widget>("Map23");