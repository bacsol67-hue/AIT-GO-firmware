// === HARDEN (non-invasive) ===
// APP VERSION – console.log-ban látható, így biztos tudni melyik verzió fut
const APP_JS_VERSION = '2026-03-12-v5';
console.log('[APP] app.js version:', APP_JS_VERSION);
window.addEventListener('unhandledrejection', e => { try{console.warn('Unhandled promise (ignored):', e.reason);}catch(_){}});
window.addEventListener('error', e => { try{console.warn('Window error (soft):', e.message || e.error);}catch(_){}});

// ===================================================================================
// == AIT-GO Web App - API-VAL MÓDOSÍTOTT VÉGLEGES KÓD
// ===================================================================================

const mockStrings = {
  "hu": {
    "language_name": "Magyar",
    "language_label": "Nyelv",
    "nav_clients": "Kliensek",
    "nav_calibration": "Fejhallgató",
    "nav_activate": "Aktiválás",
    "nav_log": "Napló",
    "volume_set_for_age_asd": "Egységes hangerő beállítva (alacsony életkor / autizmus spektrumzavar miatt).",
    "stuttering_volume_reduction": "Beszédzavar: bal hangerő csökkentve (11-20. alkalom).",

    "modal_pre_activation_check_title": "Aktiválás Előtti Ellenőrzés",

// Fejhallgató állapota (vezetékkel VAGY BT)
"modal_bt_status": "Fejhallgató",
"modal_bt_connected": "Csatlakoztatva",
"modal_bt_disconnected": "Nincs csatlakoztatva",

// Eszköz akkumulátor
"modal_device_battery": "Eszköz akkumulátor",
"modal_battery_unknown": "Ismeretlen",

// Fejhallgató kalibráció
"modal_calibration_status": "Fejhallgató kalibráció",
"modal_calibration_ready": "Kész",
"modal_calibration_missing": "Hiányzik",

"modal_warning_title": "Figyelem:",

// FIGYELEM: ezt most általános „nincs fejhallgató” üzenetre használjuk
"modal_warning_bt_disconnected": "Nincs fejhallgató csatlakoztatva!",

"modal_warning_device_low_battery": "Az eszköz akkumulátora hamarosan lemerül!",
"modal_warning_calibration_missing": "A fejhallgató kalibráció hiányzik!",

// Ez most nem kell, de maradhat
"modal_headphone_battery": "Fejhallgató akkumulátor",
"modal_warning_headphone_low_battery": "A fejhallgató akkumulátora hamarosan lemerül!",

    "modal_success_message": "Minden rendben, az eszköz készen áll az aktiválásra.",
    "modal_button_cancel": "Mégse",
    "modal_button_activate_anyway": "Aktiválás Mindenképp",
    "modal_button_activate": "Aktiválás",

    "header_title": "Tréneri Felület",
    "age_label": "Életkor",
    "age_not_specified": "Nincs megadva",
    "age_invalid_date": "Érvénytelen dátum",
    "age_year": "év",
    "age_month": "hónap",
    "no_data_available": "Nincs adat",
    "clients_title": "Kliensek",
    "new_client_btn": "Új Kliens Hozzáadása",
    "clients_add_new": "Új kliens hozzáadása",
    "clients_table_edit": "Szerkesztés",
    "clients_table_play": "Indítás",
    "clients_table_done": "Befejezett",
    "clients_table_filters": "Szűrők",
    "clients_table_eta": "Várható vége",
    "clients_refresh": "Frissítés",
    "clients_table_delete": "Törlés",
    "datasheet_title": "Kliens Adatlap",
    "basic_info_title": "Alapadatok",
    "name_label": "Név",
    "dob_label": "Születési idő",
    "diagnostics_title": "Diagnosztikai adatok",
    "asd_label": "Autizmus spektrumzavar",
    "stuttering_label": "Beszéd- és nyelvi zavar",
    "audiogram_label": "Rendelkezik audiogrammal",
    "audiogram_results_title": "Audiológiai Eredmények",
    "audiogram_input_title": "Adja meg az audiológiai vizsgálat eredményét!",
    "left_ear": "Bal fül",
    "right_ear": "Jobb fül",
    "evaluate_title": "Kiértékelés",
    "plan_gen_title": "Tervgenerálás",
    "basic_btn": "Alapbeállítás",
    "recommended_btn": "Ajánlott Beállítás",
    "evaluate_btn": "Kiértékelés",
    "training_plan_title": "Részletes Tréningterv",
    "session": "alkalom",
    "volume_l": "Bal hangerő",
    "volume_r": "Jobb hangerő",
    "filters": "Szűrők",
    "save_btn": "Mentés",
    "cancel_btn": "Mégsem",
    "delete_btn": "Kliens Törlése",
    "delete_confirm": "Biztosan törli ezt a klienst? Ez a művelet nem vonható vissza.",
    "back_btn": "Vissza a listához",
    "edit_btn": "Szerkesztés",
    "action_header": "Művelet",
    "name_header": "Név",
    "page_under_dev": "Ez a felület még fejlesztés alatt áll.",
    "save_success": "Sikeresen mentve!",
    "delete_success": "Kliens törölve!",
    "basic_plan_applied": "Alapbeállítások alkalmazva!",
    "recommendation_generated": "Ajánlott beállítások legenerálva és alkalmazva!",
    "recommendation_requires_audiogram": "Az ajánlott beállításhoz rögzített audiogram szükséges!",
    "no_filter_needed": "Szűrés beállítására nincs szükség.",
    "filters_set": "Beállított szűrők:",
    "right_ear_eval": "Jobb fül",
    "left_ear_eval": "Bal fül",
    "avg_short": "átlag",
    "peaks_short": "Szűréshez figyelembe vett csúcsok",
    "hearing_loss_recommendation": "Halláscsökkenés miatt szűrők nem javasoltak.",
    "too_many_peaks_recommendation": "Túl sok összesített csúcs miatt szűrők nem javasoltak.",
    "training_repeat_recommended": "A tréning ismétlése 6-9 hónap múlva javasolt.",
    "dominance_title": "Fül Dominancia",
    "dominant_ear": "Domináns fül",
    "sound_sensitivity_title": "Átlagosnál érzékenyebb hallás",
    "points_below_zero_db": "pont 0 dB alatt",
    "pta_title": "Beszédértési Átlag (PTA)",
    "medical_warning": "Figyelmeztetés: Az eredmények az ép hallástartományon kívüli értékeket tartalmaznak. Orvosi/audiológiai kivizsgálás javasolt.",
    "clients_instructions": "Itt történik a tréning személyre szabása, az audiogramok kiértékelése és a 10 napos tréning pontos beállítása. Új kliens hozzáadásához kattints a gombra, vagy válassz egy meglévőt a szerkesztéshez.",
    "sync_instructions": "Ezen az oldalon tudja a kiválasztott kliensek adatait az AIT-GO eszközre másolni. Ellenőrizze az eszköz állapotát és válassza ki a szinkronizálandó klienseket.",
    "log_instructions": "Tréning haladás és audio szűrők aktuális állapota. Az adatok a Frissítés gombbal szinkronizálhatók.",
    "calib_title": "Fejhallgató Kalibráció",
    "calib_instructions": "Helyezze a zajszintmérőt a fejhallgató fülpárnájára. A kalibráció elindítása után a rendszer automatikusan beállítja a hangerőszinteket. Minden szintnél írja be a műszeren leolvasott dB értéket, majd kattintson a 'Rögzít' gombra.",
    "calib_start_btn": "Kalibráció Indítása",
    "calib_step_title": "Mérés",
    "calib_volume_level": "Hangerő Beállítása",
    "calib_measured_db": "Mért érték (dB)",
    "calib_record_btn": "Rögzít",
    "calib_table_header_percent": "Beállított Hangerő (%)",
    "calib_table_header_db": "Mért Hangerő (dB)",
    "calib_finish_btn": "Kalibráció Mentése az Eszközre",
    "calib_complete_title": "Kalibráció Befejezve",
    "calib_complete_text": "Az értékek rögzítve. A mentéshez kattintson a lenti gombra.",
    "calib_success_notification": "Kalibráció sikeresen mentve!",
    "calib_hp_section_title": "Fejhallgató Adatai",
    "calib_hp_type_label": "Fejhallgató típusa",
    "calib_hp_type_placeholder": "pl. AKG K271, Sennheiser HD 280...",
    "calib_hp_serial_label": "Azonosító / sorozatszám",
    "calib_hp_serial_placeholder": "pl. SN-20240312-01",
    "calib_hp_notes_label": "Megjegyzés",
    "calib_hp_notes_placeholder": "pl. bal pár, padded ear cushion...",
    "calib_training_active_warning": "⚠️ Tréning aktív – kalibráció nem indítható lejátszás közben",
    "log_title": "Tréning Napló",
    "log_refresh_btn": "Frissítés",
    "log_download_btn": "Exportálás (CSV)",
    "log_clear_btn": "Napló Törlése",
    "log_clear_confirm": "Biztosan törli a teljes eseménynaplót az eszközről? Ez a művelet nem vonható vissza.",
    "log_cleared_notification": "Napló sikeresen törölve.",
    "log_table_header_time": "Időbélyeg",
    "log_table_header_event": "Esemény",
    "log_table_header_details": "Részletek",
    "sync_title": "AIT-GO Eszköz Aktiválása",
    "sync_status_title": "Eszköz Jelenlegi Állapota",
    "sync_last_sync": "Az AIT-tréning kezdete",
    "sync_synced_clients": "A tréningen részt vevő(k)",
    "training_end_date": "Várható tréning befejezés",
    "sync_no_clients": "Nincsenek kliensek az eszközön.",
    "sync_select_clients_title": "Aktiválandó Kliensek Kiválasztása",
    "sync_select_all": "Összes kijelölése",
    "sync_deselect_all": "Kijelölés törlése",
    "sync_action_btn": "Kijelölt Kliensek Aktiválása az Eszközön",
    "sync_success_notification": "Sikeres aktiválás!",
    "sync_no_selection_alert": "Kérlek, válassz ki legalább egy klienst az aktiváláshoz.",
    "sync_clear_btn": "Eszköz Memóriájának Törlése",
    "sync_clear_confirm": "Biztosan törli az összes kliens adatot az eszközről? Ezzel az eszköz alaphelyzetbe áll.",
    "sync_cleared_notification": "Eszköz memóriája sikeresen törölve.",
    "calibration_title": "Fejhallgató kalibráció",
  "calibration_subtitle": "dBFS alapú hangerőbeállítás és tesztlejátszás",

  "alt_filters_enabled_label": "Berard alul/felül-áteresztő szűrés alkalmazása",
  "alt_filters_enabled_hint": "Zene ellenőrzéshez ideiglenesen kikapcsolható. A notch (lyuk)szűrők ettől függetlenek.",

  "notch_filter_label": "Notch (lyuk) szűrők – valós idejű vezérlés",
  "notch_filter_hint": "Jelöljön meg egy vagy több frekvenciát a lyukszűrő azonnali alkalmazásához lejátszás közben (Q=4, max. 2 aktív notch egyidejűleg).",

  "calibration_test_section_title": "Hangerő és tesztlejátszás",
  "calibration_target_volume_label": "Cél hangerő",
  "calibration_set_label": "Beállítva",
  "calibration_slider_hint": "A csúszkával a fejhallgató aktuális hangerőszintjét állítod.",
  "test_volume_scale_label": "Hangerő szint (1–40 / 46–85 dB)",
  "test_pink_noise_btn": "Rózsaszínzaj",
  "test_sweep_btn": "Sweep teszt",
  "test_channel_check_btn": "Jobb/Bal ellenőrzés",
  "test_music_prev": "Előző",
  "test_music_next": "Következő",
  "test_music_play": "Zene lejátszás",
  "test_stop_btn": "Leállítás",
  "test_no_music": "Nincs zene az SD kártyán",
  "test_channel_checking": "Csatorna ellenőrzés folyamatban...",
  "calib_no_calib_warning": "⚠️ Nincs mentett kalibráció – tréning nem indítható!",

  "calibration_test_white_noise_btn": "Teszt fehérzaj",
  "calibration_test_music_btn": "Teszt zene",
  "calibration_test_stop_btn": "Leállítás",
  "active_client_on_device": "Aktív kliens az eszközön",
"no_active_client": "Nincs aktív kliens"
  },
  "en": {
    "language_name": "English",
    "language_label": "Language",
    "nav_clients": "Clients",
    "nav_calibration": "Headphone",
    "nav_activate": "Activation",
    "nav_log": "Log",
    "volume_set_for_age_asd": "Flat volume set (due to young age / autism spectrum disorder).",
    "stuttering_volume_reduction": "Stuttering: left volume reduced (sessions 11-20).",

    "modal_pre_activation_check_title": "Pre-Activation Check",

// Headphone state (wired OR BT)
"modal_bt_status": "Headphones",
"modal_bt_connected": "Connected",
"modal_bt_disconnected": "Not connected",

"modal_device_battery": "Device Battery",
"modal_battery_unknown": "Unknown",

// Headphone calibration
"modal_calibration_status": "Headphone calibration",
"modal_calibration_ready": "Ready",
"modal_calibration_missing": "Missing",

"modal_warning_title": "Warning:",

// Általános: nincs fejhallgató
"modal_warning_bt_disconnected": "No headphones connected!",

"modal_warning_device_low_battery": "The device battery is low!",
"modal_warning_calibration_missing": "Headphone calibration is missing!",

"modal_headphone_battery": "Headphone Battery",
"modal_warning_headphone_low_battery": "The headphone battery is low!",

    "modal_success_message": "Everything is OK, the device is ready for activation.",
    "modal_button_cancel": "Cancel",
    "modal_button_activate_anyway": "Activate Anyway",
    "modal_button_activate": "Activate",
    "header_title": "Trainer Interface",
    "age_label": "Age",
    "age_not_specified": "Not specified",
    "age_invalid_date": "Invalid date",
    "age_year": "years",
    "age_month": "months",
    "no_data_available": "No data available",
    "clients_title": "Clients",
    "new_client_btn": "Add New Client",
    "clients_add_new": "Add new client",
    "clients_table_edit": "Edit",
    "clients_table_play": "Start",
    "clients_table_done": "Completed",
    "clients_table_filters": "Filters",
    "clients_table_eta": "Expected end",
    "datasheet_title": "Client Datasheet",
    "basic_info_title": "Basic Info",
    "name_label": "Name",
    "dob_label": "Date of Birth",
    "diagnostics_title": "Diagnostic Data",
    "asd_label": "Autism spectrum disorder",
    "stuttering_label": "Speech and language disorder",
    "audiogram_label": "Has audiogram data",
    "audiogram_results_title": "Audiological Results",
    "audiogram_input_title": "Enter the audiological test results!",
    "left_ear": "Left ear",
    "right_ear": "Right ear",
    "evaluate_title": "Evaluation",
    "plan_gen_title": "Plan Generation",
    "basic_btn": "Basic Settings",
    "recommended_btn": "Recommended Settings",
    "evaluate_btn": "Evaluate",
    "training_plan_title": "Detailed Training Plan",
    "session": "session",
    "volume_l": "Left volume",
    "volume_r": "Right volume",
    "filters": "Filters",
    "save_btn": "Save",
    "cancel_btn": "Cancel",
    "delete_btn": "Delete Client",
    "delete_confirm": "Are you sure you want to delete this client? This action cannot be undone.",
    "back_btn": "Back to list",
    "edit_btn": "Edit",
    "action_header": "Action",
    "name_header": "Name",
    "page_under_dev": "This section is under development.",
    "save_success": "Saved successfully!",
    "delete_success": "Client deleted!",
    "basic_plan_applied": "Basic settings applied!",
    "recommendation_generated": "Recommended settings have been generated and applied!",
    "recommendation_requires_audiogram": "Recommended settings require saved audiogram data!",
    "no_filter_needed": "No filtering needed.",
    "filters_set": "Filters set:",
    "right_ear_eval": "Right ear",
    "left_ear_eval": "Left ear",
    "avg_short": "avg",
    "peaks_short": "Peaks considered for filtering",
    "hearing_loss_recommendation": "Filters are not recommended due to hearing loss.",
    "too_many_peaks_recommendation": "Filters are not recommended due to too many combined peaks.",
    "training_repeat_recommended": "Repetition of the training is recommended in 6-9 months.",
    "dominance_title": "Ear Dominance",
    "dominant_ear": "Dominant ear",
    "sound_sensitivity_title": "More sensitive hearing than average",
    "points_below_zero_db": "point(s) below 0 dB",
    "pta_title": "Pure Tone Average (PTA)",
    "medical_warning": "Warning: Results contain values outside the normal hearing range. Medical/audiological examination is recommended.",
    "clients_instructions": "This is where the training is personalized, audiograms are evaluated, and the 10-day training plan is precisely configured. To add a new client, click the button, or select an existing one to edit.",
    "sync_instructions": "On this page, you can copy the selected clients' data to the AIT-GO device. Please check the device status and select the clients to sync.",
    "log_instructions": "Training progress and current audio filter status. Use the Refresh button to sync data.",
    "calib_title": "Headphone Calibration",
    "calib_instructions": "Place the sound level meter on the headphone's earcup. After starting the calibration, the system will automatically set the volume levels. At each level, enter the measured dB value, then click the 'Record' button.",
    "calib_start_btn": "Start Calibration",
    "calib_step_title": "Measurement",
    "calib_volume_level": "Set Volume",
    "calib_measured_db": "Measured Value (dB)",
    "calib_record_btn": "Record",
    "calib_table_header_percent": "Set Volume (%)",
    "calib_table_header_db": "Measured dB",
    "calib_finish_btn": "Save Calibration to Device",
    "calib_complete_title": "Calibration Complete",
    "calib_complete_text": "The values have been recorded. Click the button below to save.",
    "calib_success_notification": "Calibration saved successfully!",
    "calib_hp_section_title": "Headphone Details",
    "calib_hp_type_label": "Headphone model",
    "calib_hp_type_placeholder": "e.g. AKG K271, Sennheiser HD 280...",
    "calib_hp_serial_label": "ID / serial number",
    "calib_hp_serial_placeholder": "e.g. SN-20240312-01",
    "calib_hp_notes_label": "Notes",
    "calib_hp_notes_placeholder": "e.g. left pair, padded ear cushion...",
    "calib_training_active_warning": "⚠️ Training active – calibration cannot be started during playback",
    "log_title": "Training Log",
    "log_refresh_btn": "Refresh",
    "log_download_btn": "Export (CSV)",
    "log_clear_btn": "Clear Log",
    "log_clear_confirm": "Are you sure you want to delete the entire event log from the device? This action cannot be undone.",
    "log_cleared_notification": "Log cleared successfully.",
    "log_table_header_time": "Timestamp",
    "log_table_header_event": "Event",
    "log_table_header_details": "Details",
    "sync_title": "AIT-GO Device Activation",
    "sync_status_title": "Current Device Status",
    "sync_last_sync": "AIT Training Start",
    "sync_synced_clients": "Training Participant(s)",
    "training_end_date": "Expected Training End",
    "sync_no_clients": "No clients on the device.",
    "sync_select_clients_title": "Select Clients to Activate",
    "sync_select_all": "Select All",
    "sync_deselect_all": "Deselect All",
    "sync_action_btn": "Activate Selected Clients on Device",
    "sync_success_notification": "Activation successful!",
    "sync_no_selection_alert": "Please select at least one client to activate.",
    "sync_clear_btn": "Clear Device Memory",
    "sync_clear_confirm": "Are you sure you want to delete all client data from the device? This will reset the device.",
    "sync_cleared_notification": "Device memory cleared successfully.",
    "calibration_title": "Headphone Calibration",
  "calibration_subtitle": "dBFS-based volume control and test playback",

  "alt_filters_enabled_label": "Apply Berard low/high-pass switching filters",
  "alt_filters_enabled_hint": "You can temporarily disable this for subjective music checking. Notch filters are independent.",

  "notch_filter_label": "Notch filters – real-time control",
  "notch_filter_hint": "Select one or more frequencies to apply notch filtering during playback (Q=4, max. 2 active notch filters simultaneously).",

  "calibration_test_section_title": "Volume and Test Playback",
  "calibration_target_volume_label": "Target loudness",
  "calibration_set_label": "Set to",
  "calibration_slider_hint": "Use the slider to set the current headphone loudness.",
  "test_volume_scale_label": "Volume level (1–40 / 46–85 dB)",
  "test_pink_noise_btn": "Pink noise",
  "test_sweep_btn": "Sweep test",
  "test_channel_check_btn": "L/R check",
  "test_music_prev": "Previous",
  "test_music_next": "Next",
  "test_music_play": "Play music",
  "test_stop_btn": "Stop",
  "test_no_music": "No music on SD card",
  "test_channel_checking": "Channel check in progress...",
  "calib_no_calib_warning": "⚠️ No calibration saved – training cannot start!",

  "calibration_test_white_noise_btn": "Test white noise",
  "calibration_test_music_btn": "Test music",
  "calibration_test_stop_btn": "Stop",
  "active_client_on_device": "Active client on device",
"no_active_client": "No active client"
  }
};

const getText = (key) => {
  const langObject = mockStrings[currentLang];
  const fallbackLangObject = mockStrings['en'];
  if (langObject && langObject[key]) return langObject[key];
  if (fallbackLangObject && fallbackLangObject[key]) return fallbackLangObject[key];
  return `[${key}]`;
};

let mockClients = [];

// --- KLIENSEK TÁROLÁSA (böngésző + eszköz) ---

const CLIENTS_STORAGE_KEY = 'aitgo_clients_v1';

function loadClientsFromStorage() {
  try {
    const raw = localStorage.getItem(CLIENTS_STORAGE_KEY);
    if (!raw) return null;
    const parsed = JSON.parse(raw);
    if (!Array.isArray(parsed)) return null;
    return parsed.map(normalizeClient);
  } catch (e) {
    console.warn('[Clients] Failed to parse localStorage data', e);
    return null;
  }
}

function saveClientsToStorage() {
  try {
    localStorage.setItem(CLIENTS_STORAGE_KEY, JSON.stringify(mockClients));
  } catch (e) {
    console.warn('[Clients] Failed to save to localStorage', e);
  }
}

// --- Kliens adat normalizálás ---
// Biztosítja, hogy az audiogram tömbök mindig 11 elemesek,
// a trainings.f tömbök mindig 7 elemesek (750 Hz hozzáadva),
// és az összes kötelező mező létezik.
// Hívandó: betöltés és mentés előtt is.
function normalizeClient(c) {
  if (!c) return c;
  // audiogram: mindkét fül 11 elem (AUDIOGRAM_FREQUENCIES hossza)
  if (!c.audiogram) c.audiogram = { l: [], r: [] };
  if (!Array.isArray(c.audiogram.l) || c.audiogram.l.length !== 11) {
    const old = Array.isArray(c.audiogram.l) ? c.audiogram.l : [];
    c.audiogram.l = Array.from({length:11}, (_, i) => (typeof old[i] === 'number' ? old[i] : 0));
  }
  if (!Array.isArray(c.audiogram.r) || c.audiogram.r.length !== 11) {
    const old = Array.isArray(c.audiogram.r) ? c.audiogram.r : [];
    c.audiogram.r = Array.from({length:11}, (_, i) => (typeof old[i] === 'number' ? old[i] : 0));
  }
  // diagnostics
  if (!c.diagnostics) c.diagnostics = { asd:false, stuttering:false, hasAudiogram:false };
  // trainings: 20 session, f tömb 7 elemű
  if (!Array.isArray(c.trainings)) c.trainings = [];
  while (c.trainings.length < 20) c.trainings.push({vl:65, vr:65, f:Array(7).fill(false)});
  c.trainings.forEach(s => {
    if (!s) return;
    if (!Array.isArray(s.f)) s.f = Array(7).fill(false);
    // 6 elemű régi f tömb -> 7 elemre bővítés (index 6 = 750 Hz, alapból false)
    while (s.f.length < 7) s.f.push(false);
  });
  return c;
}

async function fetchClientsFromDevice() {
  try {
    const resp = await fetch('/api/clients', { cache: 'no-cache' });
    if (!resp.ok) return null;
    const data = await resp.json();
    if (!Array.isArray(data)) return null;
    return data.map(normalizeClient);
  } catch (e) {
    console.warn('[Clients] Failed to load from device', e);
    return null;
  }
}

async function persistClients() {
  // 1) böngészőben elmentjük
  saveClientsToStorage();

  // 2) elküldjük az eszköznek
  try {
    const resp = await fetch('/api/clients', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(mockClients),
    });
    if (!resp.ok) {
      console.warn('[Clients] Device sync failed with status', resp.status);
    }
  } catch (e) {
    console.warn('[Clients] Device sync error', e);
  }
}

async function initClients() {
  // 1) eszközön tárolt verzió
  const fromDevice = await fetchClientsFromDevice();
  if (fromDevice) {
    mockClients = fromDevice;
    saveClientsToStorage();
    return;
  }

  // 2) böngészőben tárolt verzió
  const fromStorage = loadClientsFromStorage();
  if (fromStorage) {
    mockClients = fromStorage;
    return;
  }

  // 3) gyári alap (statikus clients.json a LittleFS-ben)
  try {
    const resp = await fetch('/clients.json', { cache: 'no-cache' });
    if (resp.ok) {
      const data = await resp.json();
      if (Array.isArray(data)) {
        mockClients = data;
        saveClientsToStorage();
        return;
      }
    }
  } catch (e) {
    console.warn('[Clients] Failed to load default clients.json', e);
  }

  mockClients = [];
}

// --- NYELVI BEÁLLÍTÁSOK KEZELÉSE ---
let initialLang = 'hu';
const userSavedLang = localStorage.getItem('language');
if (userSavedLang && mockStrings[userSavedLang]) {
  initialLang = userSavedLang;
} else {
  const browserLang = navigator.language.substring(0, 2);
  if (mockStrings[browserLang]) initialLang = browserLang;
}
let currentLang = initialLang;

let mockDeviceState = {
  lastSync: null,
  syncedClients: [],
  trainingEndDate: null
};

// Aktiválási állapot visszatöltése böngészőből (ha korábban már volt mentve)
try {
  const savedDevState = localStorage.getItem('aitgoDeviceState');
  if (savedDevState) {
    const parsed = JSON.parse(savedDevState);
    if (parsed && typeof parsed === 'object') {
      mockDeviceState.lastSync = parsed.lastSync || null;
      mockDeviceState.trainingEndDate = parsed.trainingEndDate || null;
      mockDeviceState.syncedClients = Array.isArray(parsed.syncedClients)
        ? parsed.syncedClients
        : [];
    }
  }
} catch (e) {
  console.warn('[DeviceState] Failed to restore from storage', e);
}

let mockLogData = `2025-08-22 08:00:15;DEVICE_BOOT;;
2025-08-22 08:01:22;BT_CONNECTED;JBL Tune500BT;`;

// App State
const BASIC_VOLUME_SCHEDULE = [65,65,65,65,70,70,70,70,75,75,80,80,80,80,85,85,85,85,85,85];
let isFormDirty = false;
// Kalibrációs pontok.
// 2026-01-19: A codec headroom helyreállítása után a hasznos tartomány lejjebb is
// kinyílt, ezért 5/10/15% pontokat is felveszünk, hogy a 46 dBA körüli alsó cél
// stabilan illeszthető legyen. A 100% pont szükséges, hogy a 85 dBA felső határhoz
// (ha kell) legyen referenciapont.
const CALIB_STEPS = [5,10,15,20,30,40,50,60,70,80,90,100];

// --- Notch filter mapping ---
// Firmware stores filter flags in a fixed (legacy) order.
// UI shows them ascending, so we must map between UI<->device order.
// firmware notch_freq_for_index(): 0:1000, 1:1500, 2:2000, 3:3000, 4:4000, 5:8000, 6:750
const FILTERS_UI = [750, 1000, 1500, 2000, 3000, 4000, 8000];
// Filter bit order matches firmware index order (for session plan checkboxes)
const FILTERS_DEVICE = [1000, 1500, 2000, 3000, 4000, 8000, 750];

function filterDeviceIdx(hz) {
  const i = FILTERS_DEVICE.indexOf(hz);
  return i >= 0 ? i : 0;
}

function formatHzChip(hz) {
  if (hz === 750)  return '750';
  if (hz === 1000) return '1k';
  if (hz === 1500) return '1.5k';
  return `${Math.round(hz / 1000)}k`;
}

// Per-client logs fetched from the device (single source of truth)
const LOG_CACHE = {}; // id -> TrainingLog

async function fetchClientLog(clientId){
  try{
    const _r = await fetch(`/api/log?id=${encodeURIComponent(clientId)}&t=${Date.now()}`, { cache: 'no-store' });
    const res = _r.ok ? await _r.json() : null;
    if (res && res.ok && res.log) {
      LOG_CACHE[String(clientId)] = res.log;
    }
  } catch(_){
    // ignore
  }
}
let currentCalibStepIndex = 0;
let calibrationData = [];
let currentPage = 'clients';
const AUDIOGRAM_FREQUENCIES = [125,250,500,750,1000,1500,2000,3000,4000,6000,8000];
const AUDIOGRAM_DB_MIN = -10;
const AUDIOGRAM_DB_MAX = 120;

// Lejátszási állapotok (web-oldal szintjén)
let isTherapyPlaybackActive = false;  // valódi tréning blokk megy
let isTestPlaybackActive    = false;  // kalibrációs fehérzaj / teszt zene

// --- UTILITY / API FUNCTIONS ---
// MÓDOSÍTOTT: eszköz állapotának lekérése az /api/status-ról
// Eszköz állapotának lekérése az /api/status-ról
async function fetchDeviceStatus() {
  try {
    const r = await fetch('/api/status', { cache: 'no-store' });
    if (!r.ok) throw new Error('HTTP ' + r.status);
    const s = await r.json();

    return {
      // fejhallgató jelenleg csatlakoztatva-e (BT vagy jack)
      hp_connected: !!s.hp_connected,

      // eszköz akku %
      dev_batt: (typeof s.dev_batt === 'number') ? s.dev_batt : null,

      // fejhallgató kalibráció állapota
      calib_ready: !!s.calib_ready,

      // aktív kliens az eszközön (kompatibilis több fw verzióval)
      active_idx: (typeof s.active_idx === 'number') ? s.active_idx : -1,
      active_client_id:   s.active_client_id   || s.active_id || null,
      active_client_name: s.active_client_name || s.active_name || null,
    };
  } catch (e) {
    console.warn('[Status] Failed to load from device', e);
    return {
      hp_connected: false,
      dev_batt: null,
      calib_ready: false,
      active_client_id: null,
      active_client_name: null,
    };
  }
}


// --- Presence keepalive a tréner módhoz ---
let __presenceTimer = null;

function presencePing(payload = {}) {
  return fetch('/api/presence/ping', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(payload),
    keepalive: true
  }).catch(() => {});
}

// Indításkor 10 másodpercenként küldünk PING-et
function startPresenceKeepalive() {
  if (__presenceTimer) clearInterval(__presenceTimer);
  // ha van éppen kiválasztott kliens neve, ide behelyettesíthető:
  const currentClient = (window.newClient && window.newClient.name) ? window.newClient.name : "";
  presencePing({ client: currentClient });
  __presenceTimer = setInterval(() => presencePing({ client: currentClient }), 10000);
}

function stopPresenceKeepalive() {
  if (__presenceTimer) { clearInterval(__presenceTimer); __presenceTimer = null; }
}

// Tab bezárásakor biztosan jelezzük a lelépést (mobilon is)
function sendPresenceLeave() {
  try {
    const payload = JSON.stringify({});
    const blob = new Blob([payload], { type: 'application/json' });

    // Presence leave jelzése
    if (navigator.sendBeacon) {
      navigator.sendBeacon('/api/presence/leave', blob);
    } else {
      fetch('/api/presence/leave', {
        method: 'POST',
        body: payload,
        headers: { 'Content-Type': 'application/json' },
        keepalive: true
      }).catch(() => {});
    }

    // TAB ELHAGYÁSAKOR CSAK A TESZT LEJÁTSZÁST ÁLLÍTJUK LE.
    // - Kalibrációs fehérzaj / teszt zene -> isTestPlaybackActive = true
    // - Terápiás blokk -> isTherapyPlaybackActive = true, de ilyenkor NEM stopolunk.
    if (isTestPlaybackActive) {
      fetch('/api/stop', {
        method: 'GET',
        keepalive: true
      }).catch(() => {});
      isTestPlaybackActive = false;
    }
  } catch(_) {}
}

// Safari/Chrome mobil extra életciklus események
window.addEventListener('freeze', sendPresenceLeave);
window.addEventListener('pagehide', sendPresenceLeave);
window.addEventListener('beforeunload', sendPresenceLeave);
document.addEventListener('visibilitychange', () => {
  if (document.visibilityState === 'hidden') sendPresenceLeave();
});

function toggleModal(show) {
  document.getElementById('modal-overlay').classList.toggle('hidden', !show);
}
function showNotification(messageKey) {
  const notification = document.getElementById('notification');
  notification.innerText = getText(messageKey);
  notification.classList.add('show');
  setTimeout(() => { notification.classList.remove('show'); }, 3000);
}

function calculateAndDisplayAge(dobString) {
  const displayElement = document.getElementById('client-age-display');
  if (!dobString) { displayElement.textContent = getText('age_not_specified'); return; }
  const birthDate = new Date(dobString);
  const today = new Date();
  if (isNaN(birthDate.getTime())) { displayElement.textContent = getText('age_invalid_date'); return; }
  let years = today.getFullYear() - birthDate.getFullYear();
  let months = today.getMonth() - birthDate.getMonth();
  if (months < 0 || (months === 0 && today.getDate() < birthDate.getDate())) { years--; months += 12; }
  displayElement.textContent = `${years} ${getText('age_year')} ${months} ${getText('age_month')}`;
}

function updateAccordionHeader(accordionItem) {
  if (!accordionItem) return;
  const summaryElement = accordionItem.querySelector('.summary-text');
  const content = accordionItem.querySelector('.accordion-content');
  if (!summaryElement || !content) return;
  const volumeInputs = content.querySelectorAll('.volume-control input[type="number"]');
  const vl = volumeInputs[0].value;
  const vr = volumeInputs[1].value;
  const filters = [1000,1500,2000,3000,4000,8000];
  const checkboxes = content.querySelectorAll('.filter-grid input[type="checkbox"]');
  const activeFilters = Array.from(checkboxes)
    .map((cb, index) => cb.checked ? (filters[index] < 1000 ? filters[index] : `${filters[index]/1000}k`) : null)
    .filter(Boolean).join(', ');
  const volumeSummary = `<span style="color:var(--audiogram-right-color)">R:${vr}dB</span> / <span style="color:var(--audiogram-left-color)">L:${vl}dB</span>`;
  const filterSummary = activeFilters ? `| ${getText('filters')}: ${activeFilters}` : '';
  summaryElement.innerHTML = `${volumeSummary} ${filterSummary}`;
}

// --- FORM STATE ---
function setFormDirty(){ isFormDirty = true; const b = document.getElementById('save-button'); if (b) b.removeAttribute('disabled'); }
function setFormClean(){ isFormDirty = false; const b = document.getElementById('save-button'); if (b) b.setAttribute('disabled','true'); }

// --- LANGUAGE & UI TEXT ---
function populateLanguageSelector() {
  const container = document.getElementById('lang-selector-container');
  container.innerHTML = '';
  for (const langCode in mockStrings) {
    const button = document.createElement('button');
    button.className = 'lang-button';
    button.dataset.lang = langCode;
    button.innerHTML = `${langCode.toUpperCase()} <span style="font-weight:400;">${mockStrings[langCode].language_name}</span>`;
    if (langCode === currentLang) button.classList.add('active');
    container.appendChild(button);
  }
}
function updateUiText() {
  document.getElementById('header-title-text').textContent = getText('header_title');
  document.querySelector('#nav-clients span').textContent = getText('nav_clients');
  document.querySelector('#nav-calibration span').textContent = getText('nav_calibration');
  document.querySelector('#nav-activate span').textContent = getText('nav_activate');
  document.querySelector('#nav-log span').textContent = getText('nav_log');
}
function changeLanguage(langCode) {
  currentLang = langCode;
  localStorage.setItem('language', langCode);
  document.documentElement.lang = langCode;
  populateLanguageSelector();
  renderPage(currentPage);
}

// ============================================================
// Teszt szekció állapot
// ============================================================
let g_testMusicList   = [];   // [{path, title}]
let g_testMusicIndex  = 0;    // aktuális zene indexe
let g_testMode        = null; // 'pink' | 'sweep' | 'music' | 'channel' | null
let g_channelCheckTimer = null;
let g_channelCheckStep  = 0;  // 0=jobb, 1=bal, 2=kész

// 1-40 skála -> dB (46..85)
function vol40ToDb(v40) { return 45 + Math.max(1, Math.min(40, v40)); }
// dB -> 1-40 skála
function dbToVol40(db)  { return Math.round(Math.max(1, Math.min(40, db - 45))); }

function setupCalibrationTestControls() {
  const slider = document.getElementById('test-volume');
  if (!slider) return;

  // --- Csúszka frissítés ---
  function updateVolDisplay() {
    const v40 = parseInt(slider.value, 10);
    const db  = vol40ToDb(v40);
    const el40 = document.getElementById('test-vol-display-40');
    const elDb = document.getElementById('test-vol-display-db');
    if (el40) el40.textContent = v40;
    if (elDb) elDb.textContent = db + ' dB';

    // Ha aktív lejátszás van, azonnal alkalmazza
    if (g_testMode && g_testMode !== 'channel') {
      const pct = getPercentForDb(db);
      if (!isNaN(pct)) {
        g_allowLiveOutputVolume = true;
        setOutputVolume(Math.round(pct));
      }
    }
  }

  slider.addEventListener('input', updateVolDisplay);
  updateVolDisplay();

  // --- Zenelista betöltése ---
  function loadMusicList() {
    return fetch('/api/files')
      .then(r => r.json())
      .then(j => {
        const files = Array.isArray(j.files) ? j.files : (Array.isArray(j) ? j : []);
        g_testMusicList = files
          .filter(f => typeof f === 'string' ? /\.(wav|mp3)$/i.test(f) : /\.(wav|mp3)$/i.test(f.path||f.name||''))
          .map(f => {
            const path = typeof f === 'string' ? f : (f.path || f.name);
            const title = path.split('/').pop().replace(/\.[^.]+$/, '');
            return { path, title };
          });
        updateMusicUI();
      })
      .catch(() => { g_testMusicList = []; updateMusicUI(); });
  }

  function updateMusicUI() {
    const titleEl = document.getElementById('test-music-title');
    const indexEl = document.getElementById('test-music-index');
    if (!g_testMusicList.length) {
      if (titleEl) titleEl.textContent = getText('test_no_music');
      if (indexEl) indexEl.textContent = '';
      return;
    }
    const cur = g_testMusicList[g_testMusicIndex];
    if (titleEl) titleEl.textContent = cur ? cur.title : '—';
    if (indexEl) indexEl.textContent = `${g_testMusicIndex + 1} / ${g_testMusicList.length}`;
  }

  setTimeout(loadMusicList, 400); // késleltetés

  // --- Mód gombok vizuális állapota ---
  function setActiveMode(mode) {
    g_testMode = mode;
    ['btn-pink-noise','btn-sweep','btn-music-play'].forEach(id => {
      const el = document.getElementById(id);
      if (el) el.classList.remove('active-toggle');
    });
    if (mode === 'pink')  { const el = document.getElementById('btn-pink-noise');  if (el) el.classList.add('active-toggle'); }
    if (mode === 'sweep') { const el = document.getElementById('btn-sweep');        if (el) el.classList.add('active-toggle'); }
    if (mode === 'music') { const el = document.getElementById('btn-music-play');   if (el) el.classList.add('active-toggle'); }
    const btnPlay = document.getElementById('btn-music-play');
    if (btnPlay) btnPlay.textContent = (mode === 'music') ? '⏸' : '▶';
  }

  // --- Leállítás ---
  function stopAll() {
    stopChannelCheck();
    fetch('/api/calibration/stop', { method: 'POST' }).catch(() => {});
    g_allowLiveOutputVolume = false;
    isTestPlaybackActive = false;
    isTherapyPlaybackActive = false;
    setActiveMode(null);
    const statusEl = document.getElementById('channel-check-status');
    if (statusEl) { statusEl.style.display = 'none'; statusEl.textContent = ''; }
  }

  // --- Hangerő alkalmazása a csúszka alapján ---
  function applyCurrentVolume() {
    const v40 = parseInt(slider.value, 10);
    const db  = vol40ToDb(v40);
    const pct = getPercentForDb(db);
    g_allowLiveOutputVolume = true;
    if (!isNaN(pct)) setOutputVolume(Math.round(pct));
  }

  // --- Lejátszás indítók ---
  function startPinkNoise() {
    stopAll();
    applyCurrentVolume();
    isTestPlaybackActive = true;
    fetch('/api/calibration/start', { method:'POST',
      headers:{'Content-Type':'application/json'}, body:'{}' })
      .then(r => r.json())
      .then(j => { if (!j.ok) alert('Zajfájl nem található az SD kártyán!'); })
      .catch(() => {});
    setActiveMode('pink');
  }

  function startSweep() {
    stopAll();
    applyCurrentVolume();
    isTestPlaybackActive = true;
    fetch('/api/play', {
      method: 'GET',
      headers: {'Content-Type':'application/json'}
    });
    // /api/play?path=... GET endpoint
    const path = encodeURIComponent('/sweeping/test-sweep-20Hzto9kHz.wav');
    fetch(`/api/play?path=${path}`)
      .then(r => r.json())
      .then(j => { if (!j.ok) alert('Sweep fájl nem található: /sweeping/test-sweep-20Hzto9kHz.wav'); })
      .catch(() => {});
    setActiveMode('sweep');
  }

  function startMusic() {
    if (!g_testMusicList.length) { alert(t('test_no_music')); return; }
    stopAll();
    applyCurrentVolume();
    isTestPlaybackActive = true;
    const track = g_testMusicList[g_testMusicIndex];
    const path = encodeURIComponent(track.path);
    fetch(`/api/play?path=${path}`)
      .then(r => r.json())
      .then(j => { if (!j.ok) alert('Nem sikerült lejátszani: ' + track.title); })
      .catch(() => {});
    setActiveMode('music');
    updateMusicUI();
  }

  // --- Csatorna ellenőrzés (szinuszos beep, generált) ---
  function stopChannelCheck() {
    if (g_channelCheckTimer) { clearTimeout(g_channelCheckTimer); g_channelCheckTimer = null; }
    g_channelCheckStep = 0;
  }

  function startChannelCheck() {
    stopAll();
    applyCurrentVolume();
    isTestPlaybackActive = true;
    g_testMode = 'channel';
    g_channelCheckStep = 0;

    const statusEl = document.getElementById('channel-check-status');
    if (statusEl) statusEl.style.display = 'block';

    function playStep() {
      if (g_testMode !== 'channel') return;

      const v40 = parseInt(slider.value, 10);
      const db  = vol40ToDb(v40);
      const pct = getPercentForDb(db);
      const pctR = Math.round(isNaN(pct) ? 50 : pct);

      if (g_channelCheckStep === 0) {
        // Jobb oldal: 1000 Hz, csak R csatorna
        if (statusEl) statusEl.innerHTML = '🔊 <strong>JOBB oldal</strong> – 1000 Hz';
        fetch('/api/output', {
          method: 'POST',
          headers: {'Content-Type':'application/json'},
          body: JSON.stringify({ percent_l: 0, percent_r: pctR, allow_during_playback: true })
        }).catch(() => {});
        const path = encodeURIComponent('/system/beep_right_1000hz.wav');
        // fallback: ha nincs WAV, a backend CMD_BEEP-et küldjük
        fetch('/api/beep', {
          method: 'POST',
          headers: {'Content-Type':'application/json'},
          body: JSON.stringify({ freq_hz: 1000, duration_ms: 1500, channel: 'right' })
        }).catch(() => {});
        g_channelCheckStep = 1;
        g_channelCheckTimer = setTimeout(playStep, 2500);

      } else if (g_channelCheckStep === 1) {
        // Bal oldal: 500 Hz, csak L csatorna
        if (statusEl) statusEl.innerHTML = '🔊 <strong>BAL oldal</strong> – 500 Hz';
        fetch('/api/output', {
          method: 'POST',
          headers: {'Content-Type':'application/json'},
          body: JSON.stringify({ percent_l: pctR, percent_r: 0, allow_during_playback: true })
        }).catch(() => {});
        fetch('/api/beep', {
          method: 'POST',
          headers: {'Content-Type':'application/json'},
          body: JSON.stringify({ freq_hz: 500, duration_ms: 1500, channel: 'left' })
        }).catch(() => {});
        g_channelCheckStep = 2;
        g_channelCheckTimer = setTimeout(playStep, 2500);

      } else {
        // Kész - visszaállítjuk szimmetrikus hangerőre
        fetch('/api/output', {
          method: 'POST',
          headers: {'Content-Type':'application/json'},
          body: JSON.stringify({ percent_l: pctR, percent_r: pctR, allow_during_playback: true })
        }).catch(() => {});
        if (statusEl) statusEl.innerHTML = '✅ Csatorna ellenőrzés kész';
        g_testMode = null;
        g_channelCheckStep = 0;
        setTimeout(() => {
          if (statusEl) statusEl.style.display = 'none';
        }, 2000);
      }
    }

    playStep();
  }

  // --- Eseményfigyelők ---
  document.querySelectorAll('[data-action]').forEach(btn => {
    // Csak a teszt szekcióban lévő gombok
    if (!btn.closest('.card')) return;
    btn.addEventListener('click', (e) => {
      const action = btn.dataset.action;
      if (action === 'toggle-pink-noise') {
        if (g_testMode === 'pink') stopAll(); else startPinkNoise();
      } else if (action === 'toggle-sweep') {
        if (g_testMode === 'sweep') stopAll(); else startSweep();
      } else if (action === 'music-play-toggle') {
        if (g_testMode === 'music') stopAll(); else startMusic();
      } else if (action === 'music-prev') {
        if (g_testMusicList.length) {
          g_testMusicIndex = (g_testMusicIndex - 1 + g_testMusicList.length) % g_testMusicList.length;
          if (g_testMode === 'music') startMusic(); else updateMusicUI();
        }
      } else if (action === 'music-next') {
        if (g_testMusicList.length) {
          g_testMusicIndex = (g_testMusicIndex + 1) % g_testMusicList.length;
          if (g_testMode === 'music') startMusic(); else updateMusicUI();
        }
      } else if (action === 'start-channel-check') {
        startChannelCheck();
      } else if (action === 'test-stop') {
        stopAll();
      }
    });
  });
}

// --- PAGE ROUTING ---
function renderPage(pageId, navElement = null) {
  const leavingPage = currentPage;

  // Csak akkor kérdezzünk rá a nem elmentett módosításokra,
  // ha ténylegesen egy kliens űrlapról (clients/datasheet) lépünk el.
  const needsConfirm =
    isFormDirty &&
    leavingPage &&
    (leavingPage === 'clients' || (typeof leavingPage === 'string' && leavingPage.startsWith('datasheet')));

  if (needsConfirm && !confirm("A módosítások nem lettek elmentve. Biztosan elhagyja az oldalt?")) {
    return;
  }
  if (needsConfirm) {
    isFormDirty = false;
  }

  // Ha a kalibrációs oldalról lépünk el, leállítjuk a tesztlejátszást
  if (leavingPage === 'calibration') {
    try {
      if (typeof stopTestPlayback === 'function') {
        stopTestPlayback();
      } else {
        fetch('/api/stop').catch(() => {});
      }
    } catch (_) {}
  }

  // Ha a kliensek oldalról lépünk el, leállítjuk az élő session poll-t
  if (leavingPage === 'clients' && pageId !== 'clients') {
    stopLiveSessionPoll();
  }

  if (navElement) {
    currentPage = pageId;
    document.querySelectorAll('aside a').forEach(el => el.classList.remove('active'));
    navElement.classList.add('active');
  } else {
    const pageName = (pageId.startsWith('datasheet')) ? 'clients' : pageId;
    const activeLink = document.getElementById(`nav-${pageName}`);
    if (activeLink) {
      document.querySelectorAll('aside a').forEach(el => el.classList.remove('active'));
      activeLink.classList.add('active');
    }
    // Itt is frissítsük a currentPage-et, hogy a fenti logika konzisztens legyen
    currentPage = pageId;
  }

  updateUiText();

  if (pageId.startsWith('datasheet_')) {
    const idPart = pageId.substring('datasheet_'.length);
    renderClientDatasheetPage(idPart);
  } else {
    const router = {
      'clients': renderClientListPage,
      'calibration': renderCalibrationPage,
      'log': renderLogPage,
      'activate': renderActivatePage,
    };
    const fn = router[pageId];
    if (fn) fn();
    else document.getElementById('content-area').innerHTML =
      `<article><h2>${getText('nav_'+pageId) || 'Ismeretlen oldal'}</h2><p>${getText('page_under_dev')}</p></article>`;
  }
}

// --- AUDIOGRAM DRAWING ---
function drawAudiogram(side) {
  const canvas = document.getElementById(`audiogram-canvas-${side}`);
  if (!canvas) return;
  const ctx = canvas.getContext('2d');
  const dpr = window.devicePixelRatio || 1;
  const rect = canvas.getBoundingClientRect();
  canvas.width = rect.width * dpr;
  canvas.height = rect.height * dpr;
  ctx.scale(dpr, dpr);
  const w = rect.width, h = rect.height;
  const paddingTop = 20, paddingBottom = 30, paddingLeft = 55, paddingRight = 10;
  const plotWidth = w - paddingLeft - paddingRight;
  const plotHeight = h - paddingTop - paddingBottom;
  const rootStyles = getComputedStyle(document.documentElement);
  ctx.clearRect(0, 0, w, h);
  ctx.fillStyle = rootStyles.getPropertyValue('--card-bg-color').trim();
  ctx.fillRect(0, 0, w, h);
  const freqPositions = [0,0.15,0.3,0.4,0.5,0.6,0.7,0.8,0.9,0.95,1];
  const getX = (i) => paddingLeft + plotWidth * freqPositions[i];
  const getY = (db) => paddingTop + (((db - AUDIOGRAM_DB_MIN) / (AUDIOGRAM_DB_MAX - AUDIOGRAM_DB_MIN)) * plotHeight);
  ctx.strokeStyle = rootStyles.getPropertyValue('--audiogram-grid-color').trim();
  ctx.lineWidth = 1;
  ctx.font = '10px ' + rootStyles.getPropertyValue('--pico-font-family');
  ctx.fillStyle = rootStyles.getPropertyValue('--pico-muted-color').trim();
  ctx.textAlign = 'center';
  AUDIOGRAM_FREQUENCIES.forEach((freq, i) => {
    const x = getX(i);
    ctx.beginPath(); ctx.moveTo(x, paddingTop); ctx.lineTo(x, paddingTop + plotHeight); ctx.stroke();
    const label = freq < 1000 ? freq : `${freq / 1000}k`;
    ctx.fillText(label, x, paddingTop + plotHeight + 15);
  });
  ctx.textAlign = 'right';
  for (let db = AUDIOGRAM_DB_MIN; db <= AUDIOGRAM_DB_MAX; db += 10) {
    const y = getY(db);
    ctx.beginPath(); ctx.moveTo(paddingLeft - 5, y); ctx.lineTo(paddingLeft + plotWidth, y); ctx.stroke();
    ctx.fillText(db, paddingLeft - 8, y + 3);
  }
  ctx.fillText("dB HL", paddingLeft - 8, paddingTop - 10);

  const values = AUDIOGRAM_FREQUENCIES.map((_, i) => {
    const input = document.getElementById(`audiogram-${side}-${i}`);
    return input ? parseInt(input.value, 10) : null;
  }).filter(v => v !== null);
  if (values.length !== AUDIOGRAM_FREQUENCIES.length) return;

  const color = rootStyles.getPropertyValue(side === 'l' ? '--audiogram-left-color' : '--audiogram-right-color').trim();
  ctx.strokeStyle = color; ctx.fillStyle = color; ctx.lineWidth = 2;
  ctx.beginPath();
  values.forEach((db, i) => { const x = getX(i); const y = getY(db); if (i===0) ctx.moveTo(x, y); else ctx.lineTo(x, y); });
  ctx.stroke();
  values.forEach((db, i) => {
    const x = getX(i); const y = getY(db);
    ctx.beginPath();
    if (side === 'r') { ctx.arc(x, y, 4, 0, 2 * Math.PI); ctx.stroke(); }
    else { ctx.moveTo(x-4, y-4); ctx.lineTo(x+4, y+4); ctx.moveTo(x+4, y-4); ctx.lineTo(x-4, y+4); ctx.stroke(); }
  });
}

// --- PAGE RENDERERS ---
function renderClientListPage(){
  const contentArea = document.getElementById('content-area');

  const maxClients = 3;
  const canAdd = (mockClients.length < maxClients);

  const pencilSvg = `
    <svg xmlns="http://www.w3.org/2000/svg" width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
      <path d="M12 20h9"></path>
      <path d="M16.5 3.5a2.1 2.1 0 0 1 3 3L7 19l-4 1 1-4 12.5-12.5z"></path>
    </svg>`;
  const playSvg = `
    <svg xmlns="http://www.w3.org/2000/svg" width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
      <polygon points="6 3 20 12 6 21 6 3"></polygon>
    </svg>`;

  const plusSvg = `
    <svg xmlns="http://www.w3.org/2000/svg" width="44" height="44" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
      <line x1="12" y1="5" x2="12" y2="19"></line>
      <line x1="5" y1="12" x2="19" y2="12"></line>
    </svg>`;

  const trashSvg = `
    <svg xmlns="http://www.w3.org/2000/svg" width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
      <polyline points="3 6 5 6 21 6"></polyline>
      <path d="M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6"></path>
      <path d="M10 11v6"></path>
      <path d="M14 11v6"></path>
      <path d="M9 6V4a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v2"></path>
    </svg>`;

  const thEditSvg = pencilSvg.replace('width="18" height="18"', 'width="16" height="16"');
  const thPlaySvg = playSvg.replace('width="18" height="18"', 'width="16" height="16"');
  const thTrashSvg = trashSvg.replace('width="18" height="18"', 'width="16" height="16"');
  const plusCard = `
    <div class="client-add-row">
      <button class="client-add-card" data-page-id="datasheet_new" ${canAdd ? "" : "disabled"} aria-label="${getText('clients_add_new')}">
        ${plusSvg}
      </button>
      <div class="client-add-text">
        <div class="client-add-title">${getText('clients_add_new')}</div>
        <div class="client-add-sub">${canAdd ? "" : "(max. 3 kliens / családi tréning)"}</div>
      </div>
    </div>
  `;

// Display labels are derived from FILTERS_UI/FILTERS_DEVICE mapping.

  function getFilterChips(client){
    try{
      if (!client || !Array.isArray(client.trainings)) return '';
      const usedHz = new Set();
      client.trainings.forEach(s => {
        if (s && Array.isArray(s.f)) {
          // s.f is stored in FILTERS_DEVICE order
          s.f.forEach((on, di) => { if (on && FILTERS_DEVICE[di]) usedHz.add(FILTERS_DEVICE[di]); });
        }
      });
      const chips = [...usedHz]
        .sort((a,b)=>a-b)
        .map(hz => `<span class="chip">${formatHzChip(hz)}</span>`)
        .join(' ');
      return chips || `<span class="muted">—</span>`;
    } catch(_){
      return `<span class="muted">—</span>`;
    }
  }

  function getDoneInfo(clientId){
    const log = LOG_CACHE[String(clientId)];
    if (!log) return { n: 0, has: false };
    let n = parseInt(log.last_completed_block || 0, 10);
    if (!Number.isFinite(n)) n = 0;
    n = Math.max(0, Math.min(20, n));
    return { n, has: true };
  }

  function getEta(clientId, isActive){
    if (!isActive) return '—';
    const log = LOG_CACHE[String(clientId)];
    if (!log || !log.activated_epoch) return '—';
    const t0 = parseInt(log.activated_epoch, 10);
    if (!Number.isFinite(t0) || t0 <= 0) return '—';
    const finish = new Date((t0 + 10*24*3600) * 1000);
    // keep the original HU look (YYYY. MM. DD.)
    const yyyy = finish.getFullYear();
    const mm = String(finish.getMonth()+1).padStart(2,'0');
    const dd = String(finish.getDate()).padStart(2,'0');
    return `${yyyy}. ${mm}. ${dd}.`;
  }
  
// Remove stale per-client cache entries after clients are deleted/recreated
function pruneClientLocalCache(validIds){
  try{
    const ids = new Set((validIds||[]).map(v=>String(v)));
    const keysToRemove = [];
    for (let i=0;i<localStorage.length;i++){
      const k = localStorage.key(i);
      if (!k) continue;
      if (k.startsWith('client_done_') || k.startsWith('client_eta_')) {
        const id = k.substring(k.lastIndexOf('_')+1);
        if (!ids.has(String(id))) keysToRemove.push(k);
      }
    }
    keysToRemove.forEach(k=>localStorage.removeItem(k));
    if (ids.size===0){
      localStorage.removeItem('active_client_id');
      localStorage.removeItem('active_client_name');
    }
  }catch(_){}
}

async function refreshClientsPage() {
    // Frissítsük a kliens listát az eszközről + aktív kliens állapotot
    try {
      // kis "soft" jelzés: a gombon disabled
      const btn = document.querySelector('.clients-footer button[data-action="refresh-clients"]');
      if (btn) { btn.disabled = true; btn.dataset._oldText = btn.textContent; btn.textContent = '...'; }

      const fromDevice = await fetchClientsFromDevice();
      if (fromDevice) {
        mockClients = fromDevice;
        saveClientsToStorage();
      }

      const status = await fetchDeviceStatus();
      // cache status for rendering (do not trust stale localStorage after reboot / delete)
      window.__clientsLastStatus = status;
      // Fetch per-client logs from device (done/ETA come from here, not localStorage)
      await Promise.all((mockClients || []).map(c => fetchClientLog(c.id)));
} catch (e) {
      console.warn('[Clients] refresh failed', e);
    } finally {
      try{
        const btn = document.querySelector('.clients-footer button[data-action="refresh-clients"]');
        if (btn) { btn.disabled = false; btn.textContent = btn.dataset._oldText || getText('clients_refresh'); }
      }catch(_){}
      renderPage('clients');
    }
  }
  function pruneClientLocalCache(validIds){
    try{
      const ids = new Set((validIds||[]).map(v=>String(v)));
      const keysToRemove = [];
      for (let i=0;i<localStorage.length;i++){
        const k = localStorage.key(i);
        if (!k) continue;
        if (k.startsWith('client_done_') || k.startsWith('client_eta_')) {
          const id = k.substring(k.lastIndexOf('_')+1);
          if (!ids.has(String(id))) keysToRemove.push(k);
        }
      }
      keysToRemove.forEach(k=>localStorage.removeItem(k));
      if (ids.size===0){
        // extra safety: remove any leftover activation cache
        localStorage.removeItem('active_client_id');
        localStorage.removeItem('active_client_name');
      }
    }catch(_){}
  }





    const __st = window.__clientsLastStatus || {};
  const activeId = (__st.active_client_id !== undefined && __st.active_client_id !== null && __st.active_client_id !== '') ? String(__st.active_client_id) : null;
  let clientRows = mockClients.map((c, idx) => {
    const di = getDoneInfo(c.id);
    const done = di.n;
    const doneHas = di.has;
    const isActive = (activeId && String(c.id) === activeId);
    const eta = getEta(c.id, isActive);
    const doneText = (!doneHas && done===0 && eta==='—' && !isActive) ? '—/20' : `${done}/20`;
    return `
      <tr>
        <td class="col-name">${c.name || ''}</td>
        <td class="col-icon">
          <button class="icon-btn icon-btn-edit" data-page-id="datasheet_${c.id}" title="${getText('clients_table_edit')}" aria-label="${getText('clients_table_edit')}">
            ${pencilSvg}
          </button>
        </td>
        <td class="col-icon">
          <button class="icon-btn icon-btn-play ${isActive ? "active" : ""}" data-action="activate-client" data-client-id="${c.id}" title="${getText('clients_table_play')}" aria-label="${getText('clients_table_play')}">
            ${playSvg}
          </button>
        </td>
        <td class="col-done">
          <div class="done-wrap">
            <span class="done-display" role="button" tabindex="0" data-client-id="${c.id}" aria-label="${getText('clients_table_done')}">${doneText}</span>
            <input class="done-edit" type="text" inputmode="numeric" pattern="[0-9]*" maxlength="2" value="${done}" data-client-id="${c.id}" aria-label="${getText('clients_table_done')}" style="display:none">
          </div>
        </td>
        <td class="col-filters">${getFilterChips(c)}</td>
        <td class="col-eta">${eta}</td>
        <td class="col-icon">
          <button class="icon-btn icon-btn-delete" data-action="delete-client" data-client-id="${c.id}" title="${getText('clients_table_delete')}" aria-label="${getText('clients_table_delete')}">
            ${trashSvg}
          </button>
        </td>
      </tr>
    `;
  }).join('');

  if (!clientRows) {
    clientRows = `<tr><td colspan="7"><small class="muted">${getText('no_data_available')}</small></td></tr>`;
  }

  contentArea.innerHTML = `<article>
      <header>
        <h2>${getText('clients_title')}</h2>
        <p>${getText('clients_instructions')}</p>
      </header>

      <!-- Élő session státusz sáv (csak aktív tréning esetén látható) -->
      <div id="live-session-bar" style="display:none; margin-bottom:1rem; padding:0.6rem 1rem;
           border-radius:6px; background:rgba(224,32,32,0.08); border:1px solid rgba(224,32,32,0.3);
           align-items:center; justify-content:space-between; flex-wrap:wrap; gap:0.5rem;">
        <div id="live-session-info" style="font-size:0.9em;"></div>
        <button class="outline" style="padding:0.2rem 0.7rem; font-size:0.85em;" data-action="refresh-clients">
          ↺ Frissítés
        </button>
      </div>

      ${plusCard}

      <table class="clients-table" role="grid">
        <thead>
          <tr>
            <th>${getText('name_header')}</th>
            <th class="th-center th-icon" title="${getText('clients_table_edit')}">${thEditSvg}<span class="sr-only">${getText('clients_table_edit')}</span></th>
            <th class="th-center th-icon" title="${getText('clients_table_play')}">${thPlaySvg}<span class="sr-only">${getText('clients_table_play')}</span></th>
            <th class="th-center">${getText('clients_table_done')}</th>
            <th>${getText('clients_table_filters')}</th>
            <th>${getText('clients_table_eta')}</th>
            <th class="th-center">${getText('clients_table_delete')}</th>
          </tr>
        </thead>
        <tbody>${clientRows}</tbody>
      </table>

      <div class="clients-footer">
        <button class="outline" data-action="refresh-clients">${getText('clients_refresh')}</button>
      </div>
    </article>`;

  // Élő session sáv betöltése + 5s autopoll
  updateLiveSessionBar();
  startLiveSessionPoll();
}


// SZINKRON – módosítva: státusz lekérés + POST /api/clients
// SZINKRON – módosítva: státusz lekérés + POST /api/clients + állapot mentése

// --- Élő session státusz sáv (Kliensek oldal tetején) ---
let _liveSessionPollTimer = null;

function stopLiveSessionPoll() {
  if (_liveSessionPollTimer) { clearInterval(_liveSessionPollTimer); _liveSessionPollTimer = null; }
}

function startLiveSessionPoll() {
  stopLiveSessionPoll();
  // 5 másodpercenként frissül – csak egy kis /api/status hívás, nem az egész oldal
  _liveSessionPollTimer = setInterval(() => {
    if (!document.getElementById('live-session-bar')) { stopLiveSessionPoll(); return; }
    updateLiveSessionBar();
  }, 5000);
}

async function updateLiveSessionBar() {
  const bar  = document.getElementById('live-session-bar');
  const info = document.getElementById('live-session-info');
  if (!bar || !info) return;

  let st = null;
  try { const _r = await fetch(`/api/status?t=${Date.now()}`, {cache:'no-store'}); st = _r.ok ? await _r.json() : null; } catch(_) { return; }
  if (!st) return;

  const playing = !!st.playing;
  const clientName = st.active_client_name || '';

  if (!playing && !clientName) {
    bar.style.display = 'none';
    return;
  }

  bar.style.display = 'flex';

  const DEVICE_FREQS_LABEL = ['1k','1.5k','2k','3k','4k','8k','750'];
  // status endpoint nem adja vissza a szűrőket, ezért egyszerűen jelzünk
  const playIcon = playing ? (st.paused ? '⏸' : '▶') : '⏹';
  const hpIcon   = st.hp_inserted ? '🎧' : '';

  info.innerHTML = `
    <strong>${playIcon} Aktív tréning:</strong>
    <span style="margin-left:0.4rem;">${clientName || '–'}</span>
    ${hpIcon ? `<span style="margin-left:0.6rem;">${hpIcon}</span>` : ''}
    ${(playing && !st.paused) ? `<span style="margin-left:0.6rem; font-size:0.85em; color:var(--muted);">Lejátszás folyamatban</span>` : ''}
    <span style="margin-left:0.6rem; font-size:0.8em; color:var(--muted);">(auto-frissítés 5s)</span>`;
}


async function activateClient(clientId) {
  if (typeof clientId === 'undefined' || clientId === null) return;

  // Mindig a teljes (max 3) kliens listát szinkronizáljuk, de az adott kliens lesz aktív
  const clientsToSync = mockClients.slice(0, 3);
  const activeClient = clientsToSync.find(c => String(c.id) === String(clientId));
  if (!activeClient) {
    alert('Hiba: a kiválasztott kliens nem található.');
    return;
  }

  toggleModal(true);
  const modalContent = document.getElementById('modal-content');
  modalContent.innerHTML = `<progress></progress>`;

  // Eszköz státusz lekérése: fejhallgató, akku, kalibráció
  const status = await fetchDeviceStatus();

  // Toggle activation/deactivation on device (without deleting client data)
  const isActiveNow = (status.active_client_id && String(status.active_client_id) === String(clientId));
  try {
    if (isActiveNow) {
      await fetch('/api/active', { method: 'DELETE' });
      try { window.__clientsLastStatus = Object.assign({}, status || {}, { active_client_id: null }); } catch(_) {}

      toggleModal(false);
      await refreshClientsPage();
      return;
    } else {
      await fetch('/api/active', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ client_id: String(clientId) }),
      });
      // optimistic UI: mark as active immediately (real status refresh follows)
      try { window.__clientsLastStatus = Object.assign({}, status || {}, { active_client_id: String(clientId) }); } catch(_){}

      // refresh status cache so the play icon can turn green immediately
      await refreshClientsPage();
    }
  } catch (e) {
    // if endpoint not available on older firmware, we fall back to session-start flow below
    console.warn('Active toggle failed, fallback to session start side-effect', e);
  }

  let warnings = [];
  if (!status.hp_connected) warnings.push(getText('modal_warning_bt_disconnected'));
  if (status.dev_batt !== null && status.dev_batt < 20) warnings.push(getText('modal_warning_device_low_battery'));
  if (!status.calib_ready) warnings.push(getText('modal_warning_calibration_missing'));

  const hpStatusText = status.hp_connected ? getText('modal_bt_connected') : getText('modal_bt_disconnected');
  const devBattText = (status.dev_batt !== null) ? `${status.dev_batt}%` : getText('modal_battery_unknown');
  const calibText   = status.calib_ready ? getText('modal_calibration_ready') : getText('modal_calibration_missing');

  let statusHTML = `
    <h4>${getText('modal_pre_activation_check_title')}</h4>
    <p><strong>${activeClient.name}</strong></p>
    <ul>
      <li>${status.hp_connected ? '✔' : '❌'} ${getText('modal_bt_status')}: ${hpStatusText}</li>
      <li>${(status.dev_batt === null || status.dev_batt >= 20) ? '✔' : '⚠'} ${getText('modal_device_battery')}: ${devBattText}</li>
      <li>${status.calib_ready ? '✔' : '⚠'} ${getText('modal_calibration_status')}: ${calibText}</li>
    </ul>`;

  if (warnings.length > 0) {
    statusHTML += `<p><strong>${getText('modal_warning_title')}</strong><br>${warnings.join('<br>')}</p>`;
  } else {
    statusHTML += `<p>✔ ${getText('modal_success_message')}</p>`;
  }

  statusHTML += `
    <div class="modal-actions">
      <button id="modal-cancel" class="btn btn-secondary">${getText('modal_button_cancel')}</button>
      <button id="modal-confirm" class="btn">${warnings.length > 0 ? getText('modal_button_activate_anyway') : getText('modal_button_activate')}</button>
    </div>`;

  modalContent.innerHTML = statusHTML;

  document.getElementById('modal-cancel').onclick = () => toggleModal(false);

  document.getElementById('modal-confirm').onclick = async () => {
    // 1) Kliensek elküldése az eszközre (/api/clients)
    try {
      await fetch('/api/clients', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(clientsToSync),
      });
    } catch (e) {
      console.warn('POST /api/clients failed', e);
    }

    // 2) Kalibráció betöltése az eszközről (dB -> %)
    await loadCalibrationFromDevice();

    // 3) Melyik tréning blokk induljon? (később: napló alapján)
    const doneBlocks = (() => {
      const v = localStorage.getItem(`client_done_${clientId}`);
      const n = v !== null ? parseInt(v, 10) : 0;
      return Number.isFinite(n) ? Math.max(0, Math.min(20, n)) : 0;
    })();
    const blockNo = Math.min(20, doneBlocks + 1);

    // 4) Százalék számítása a tervből (első körben az adott blokk alapján)
    let percentForBlock = null;
    try {
      if (Array.isArray(activeClient.trainings) && activeClient.trainings.length >= blockNo) {
        const sessionData = activeClient.trainings[blockNo - 1];
        const vl = Number(sessionData.vl);
        const vr = Number(sessionData.vr);

        let targetDb;
        if (activeClient.diagnostics && activeClient.diagnostics.stuttering) {
          targetDb = Number.isFinite(vr) ? vr : vl;
        } else {
          if (Number.isFinite(vl) && Number.isFinite(vr)) targetDb = (vl + vr) / 2.0;
          else targetDb = Number.isFinite(vl) ? vl : vr;
        }

        const p = getPercentForDb(targetDb);
        if (!isNaN(p)) {
          const pp = Math.round(p);
          if (pp >= 0 && pp <= 100) percentForBlock = pp;
        }
      }
    } catch (_) {}

    // 5) Session indítás
    try {
      const body = { client_id: String(clientId), block: blockNo };
      if (percentForBlock !== null) body.percent = percentForBlock;

      await fetch('/api/session/start', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(body),
      });

      isTherapyPlaybackActive = true;
      isTestPlaybackActive    = false;
    } catch (e) {
      console.warn('POST /api/session/start failed', e);
      isTherapyPlaybackActive = false;
    }
// 6) ETA mentése (aktiválás +10 nap)
    try {
      const activationDate = new Date();
      const endDate = new Date(activationDate);
      endDate.setDate(activationDate.getDate() + 10);
      localStorage.setItem(`client_eta_${clientId}`, endDate.toISOString());
    } catch (_) {}

    toggleModal(false);
    renderPage('clients');
  };
}
async function synchronizeClients() {
  const selectedClientIds = [...document.querySelectorAll('#client-checkbox-list input:checked')]
    .map(cb => cb.value);  // ID-ket stringként kezeljük

  if (selectedClientIds.length === 0) {
    alert(getText('sync_no_selection_alert'));
    return;
  }

  toggleModal(true);
  const modalContent = document.getElementById('modal-content');
  modalContent.innerHTML = `<progress></progress>`;

  // Eszköz státusz lekérése: fejhallgató, akku, kalibráció
  const status = await fetchDeviceStatus();

  let warnings = [];

  // 1) Fejhallgató csatlakoztatva?
  if (!status.hp_connected) {
    warnings.push(getText('modal_warning_bt_disconnected'));  // „Nincs fejhallgató csatlakoztatva!”
  }

  // 2) Eszköz akku
  if (status.dev_batt !== null && status.dev_batt < 20) {
    warnings.push(getText('modal_warning_device_low_battery'));
  }

  // 3) Kalibráció kész?
  if (!status.calib_ready) {
    warnings.push(getText('modal_warning_calibration_missing'));
  }

  const hpStatusText = status.hp_connected
    ? getText('modal_bt_connected')       // „Csatlakoztatva”
    : getText('modal_bt_disconnected');   // „Nincs csatlakoztatva”

  const devBattText = (status.dev_batt !== null)
    ? `${status.dev_batt}%`
    : getText('modal_battery_unknown');

  const calibText = status.calib_ready
    ? getText('modal_calibration_ready')   // „Kész”
    : getText('modal_calibration_missing'); // „Hiányzik”

  let statusHTML = `
    <h4>${getText('modal_pre_activation_check_title')}</h4>
    <ul>
      <li>${status.hp_connected ? '✔' : '❌'} ${getText('modal_bt_status')}: ${hpStatusText}</li>
      <li>${(status.dev_batt === null || status.dev_batt >= 20) ? '✔' : '⚠'} ${getText('modal_device_battery')}: ${devBattText}</li>
      <li>${status.calib_ready ? '✔' : '⚠'} ${getText('modal_calibration_status')}: ${calibText}</li>
    </ul>`;

  if (warnings.length > 0) {
    statusHTML += `<p><strong>${getText('modal_warning_title')}</strong><br>${warnings.join('<br>')}</p>`;
  } else {
    statusHTML += `<p>✔ ${getText('modal_success_message')}</p>`;
  }

  statusHTML += `
    <div class="modal-actions">
      <button id="modal-cancel" class="btn btn-secondary">${getText('modal_button_cancel')}</button>
      <button id="modal-confirm" class="btn">
        ${warnings.length > 0 ? getText('modal_button_activate_anyway') : getText('modal_button_activate')}
      </button>
    </div>`;

  modalContent.innerHTML = statusHTML;

   document.getElementById('modal-cancel').onclick = () => toggleModal(false);

  document.getElementById('modal-confirm').onclick = async () => {
    const clientsToSync = mockClients.filter(client =>
      selectedClientIds.includes(String(client.id))
    );

    // Ha valami miatt nem talál egyetlen klienst sem, NE írjuk felül az eszközt üres listával
    if (clientsToSync.length === 0) {
      alert('Hiba: a kijelölt klienseket nem sikerült azonosítani az eszköz szinkronhoz.\n' +
            'Próbáld meg frissíteni az oldalt (Ctrl+F5), majd újra kijelölni a klienseket.');
      toggleModal(false);
      return;
    }

    // 1) Kijelölt kliensek elküldése az eszközre (/api/clients)
    try {
      await fetch('/api/clients', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(clientsToSync),
      });
    } catch (e) {
      console.warn('POST /api/clients failed', e);
    }

    // 2) Az első kijelölt kliens legyen AKTÍV az eszközön + session indítás
    const activeClientId = selectedClientIds[0];

    // Kiválasztjuk az aktív kliens objektumot a tervvel együtt (típusfüggetlenül)
    const activeClient = clientsToSync.find(c => String(c.id) === String(activeClientId));

    if (!activeClient) {
      alert('Hiba: az aktív kliens adatait nem sikerült megtalálni az aktiváláshoz.');
      toggleModal(false);
      return;
    }

    // Biztonságból betöltjük a fejhallgató-kalibrációt az eszközről,
    // hogy a getPercentForDb() valódi, mért görbével tudjon dolgozni.
    await loadCalibrationFromDevice();

    // Első körben az 1. blokkot indítjuk (később napló alapján léptetjük majd)
    let blockNo = 1;
    let percentForBlock = null;

    if (activeClient && Array.isArray(activeClient.trainings) && activeClient.trainings.length >= blockNo) {
      const sessionData = activeClient.trainings[blockNo - 1];
      const vl = Number(sessionData.vl);
      const vr = Number(sessionData.vr);

      // Ha dadogás (stuttering) jelölve, akkor a jobb fül (vr) értékét használjuk
      // referenciának, különben bal+jobb átlagát vesszük.
      let targetDb;
      if (activeClient.diagnostics && activeClient.diagnostics.stuttering) {
        targetDb = Number.isFinite(vr) ? vr : vl;
      } else {
        if (Number.isFinite(vl) && Number.isFinite(vr)) {
          targetDb = (vl + vr) / 2.0;
        } else {
          targetDb = Number.isFinite(vl) ? vl : vr;
        }
      }

      const p = getPercentForDb(targetDb);
      if (!isNaN(p)) {
        // Kerekítjük, és 0–100 közé szorítjuk
        const pp = Math.round(p);
        if (pp >= 0 && pp <= 100) {
          percentForBlock = pp;
        }
      }
    }

    // Session indítás a kiszámolt hangerővel (ha sikerült százalékot számolni)
    if (typeof activeClientId !== 'undefined') {
      const body = {
        client_id: activeClientId,
        block: blockNo,
      };
      if (percentForBlock !== null) {
        body.percent = percentForBlock;
      }

      try {
        await fetch('/api/session/start', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(body),
        });

        // Sikeres terápiás indítás -> jelöljük, hogy tréning blokk megy
        isTherapyPlaybackActive = true;
        isTestPlaybackActive    = false;
      } catch (e) {
        console.warn('POST /api/session/start failed', e);
        // Hiba esetén ne jelöljük aktívnak a terápiát
        isTherapyPlaybackActive = false;
      }
    }

    // 3) Lokális státusz (kijelzett dátumok a weben – böngészőben is tároljuk)
    const activationDate = new Date();
    let endDate = new Date(activationDate);
    endDate.setDate(activationDate.getDate() + 10);

    mockDeviceState.lastSync = activationDate;
    mockDeviceState.trainingEndDate = endDate;
    mockDeviceState.syncedClients = clientsToSync.map(c => c.name);

    // 3/b) Állapot elmentése localStorage-ba, hogy reload után is megmaradjon
    try {
      const toStore = {
        lastSync: mockDeviceState.lastSync,
        trainingEndDate: mockDeviceState.trainingEndDate,
        syncedClients: mockDeviceState.syncedClients,
      };
      localStorage.setItem('aitgoDeviceState', JSON.stringify(toStore));
    } catch (e) {
      console.warn('[DeviceState] Failed to store to storage', e);
    }

    showNotification('sync_success_notification');
    toggleModal(false);
    renderActivatePage();
  };
}


// ESZKÖZ TÖRLÉSE – módosítva: DELETE /api/clients
async function clearDeviceClients() {
  if (!confirm(getText('sync_clear_confirm'))) return;

  // Eszközön lévő kliensadatok törlése a firmware-ben
  try {
    const r = await fetch('/api/clients', { method: 'DELETE' });
    if (!r.ok) {
      console.warn('DELETE /api/clients failed with status', r.status);
    }
  } catch (e) {
    console.warn(e);
  }

  // Webes állapot kinullázása
  mockDeviceState.lastSync = null;
  mockDeviceState.syncedClients = [];
  mockDeviceState.trainingEndDate = null;

  // Böngészőben tárolt aktiválási állapot törlése
  try {
    localStorage.removeItem('aitgoDeviceState');
  } catch (e) {
    console.warn('[DeviceState] Failed to clear storage', e);
  }

  showNotification('sync_cleared_notification');
  renderActivatePage();
}


function renderActivatePage() {
  const contentArea = document.getElementById('content-area');

  const clientListHTML = mockClients.map(client => `
    <label>
      <input type="checkbox" name="client-sync" value="${client.id}">
      ${client.name}
    </label>`).join('<br>');

  const syncedClientsList = mockDeviceState.syncedClients.length > 0
    ? `<ul>${mockDeviceState.syncedClients.map(name => `<li>${name}</li>`).join('')}</ul>`
    : `<p><small>${getText('sync_no_clients')}</small></p>`;

  const lastSyncDisplay = mockDeviceState.lastSync
    ? new Date(mockDeviceState.lastSync).toLocaleString(currentLang === 'hu' ? 'hu-HU' : 'en-GB')
    : getText('no_data_available');

  const endDateFormatted = mockDeviceState.trainingEndDate
    ? new Date(mockDeviceState.trainingEndDate).toLocaleDateString(currentLang === 'hu' ? 'hu-HU' : 'en-GB')
    : getText('no_data_available');

  contentArea.innerHTML = `
    <article>
      <header>
        <h2>${getText('sync_title')}</h2>
        <p>${getText('sync_instructions')}</p>
      </header>

      <article>
        <header><strong>${getText('sync_status_title')}</strong></header>
        <p>
          <strong>${getText('sync_last_sync')}:</strong> ${lastSyncDisplay}<br>
          <strong>${getText('training_end_date')}:</strong> ${endDateFormatted}<br>
          <strong>${getText('sync_synced_clients')}:</strong>
        </p>
        ${syncedClientsList}
        <p>
          <strong>${getText('active_client_on_device')}:</strong>
          <span id="active-client-label">${getText('no_data_available')}</span>
        </p>
      </article>

      <section>
        <h4>${getText('sync_select_clients_title')}</h4>
        <div id="client-checkbox-list" style="margin-bottom: 1rem;">
          ${clientListHTML}
        </div>
        <hr>
        <div class="grid">
          <button class="btn" data-action="sync-clients">${getText('sync_action_btn')}</button>
          <button data-action="sync-clear" class="btn-outline">${getText('sync_clear_btn')}</button>
        </div>
      </section>
    </article>
  `;

  // Aktív kliens nevének frissítése az eszköztől
  fetchDeviceStatus()
    .then(status => {
      const span = document.getElementById('active-client-label');
      if (!span) return;
      if (status && status.active_client_name) {
        span.textContent = status.active_client_name;
      } else {
        span.textContent = getText('no_active_client');
      }
    })
    .catch(err => {
      console.warn('[Activate] /api/status hiba', err);
    });
}


function renderLogPage() {
  const contentArea = document.getElementById('content-area');
  contentArea.innerHTML = `
    <article>
      <header>
        <h2>${getText('log_title')}</h2>
        <p>${getText('log_instructions')}</p>
      </header>

      <!-- Szűrők állapota -->
      <section class="card" id="log-filter-status" style="margin-bottom:1rem;">
        <header class="card-header" style="padding:0.6rem 1rem;">
          <h4 style="margin:0;">🎛️ Audio szűrők állapota</h4>
        </header>
        <div class="card-body" style="padding:0.75rem 1rem; font-size:0.9em;" id="log-filter-body">
          <span style="color:var(--muted);">Betöltés…</span>
        </div>
      </section>

      <!-- Kliensek tréning haladása -->
      <section class="card" id="log-clients-section">
        <header class="card-header" style="padding:0.6rem 1rem;">
          <h4 style="margin:0;">📋 Kliensek tréning haladása</h4>
        </header>
        <div class="card-body" style="padding:0;" id="log-clients-body">
          <span style="color:var(--muted); padding:1rem; display:block;">Betöltés…</span>
        </div>
      </section>

      <div style="display:flex; gap:0.5rem; margin-top:1rem; flex-wrap:wrap;">
        <button class="btn" data-action="refresh-log">${getText('log_refresh_btn')}</button>
      </div>
    </article>`;
  fetchAndDisplayLog();
}

// NAPLÓ – tréning státusz és audio szűrő állapot megjelenítése
async function fetchAndDisplayLog() {
  const filterBody   = document.getElementById('log-filter-body');
  const clientsBody  = document.getElementById('log-clients-body');
  if (!filterBody || !clientsBody) return;

  let data = null;
  try {
    const _r = await fetch(`/api/logs/all?t=${Date.now()}`, {cache:'no-store'});
    data = _r.ok ? await _r.json() : null;
    if (!data) throw new Error('HTTP error');
  } catch(e) {
    filterBody.innerHTML  = `<span style="color:red;">API hiba: ${e.message}</span>`;
    clientsBody.innerHTML = `<span style="color:red;">Nem sikerült betölteni az adatokat.</span>`;
    return;
  }

  // --- Szűrők panel ---
  const audio = data.audio || {};
  const DEVICE_FREQS = [1000, 1500, 2000, 3000, 4000, 8000, 750];
  const notchF = audio.notch_filters || new Array(7).fill(false);
  const activeNotch = DEVICE_FREQS.filter((hz, i) => notchF[i]);
  const berardOn = audio.alt_filter_enabled !== false;

  filterBody.innerHTML = `
    <div style="display:flex; flex-wrap:wrap; gap:1rem; align-items:flex-start;">
      <div>
        <strong>Berard LP/HP:</strong>
        <span style="margin-left:0.4rem; padding:0.15rem 0.5rem; border-radius:4px; font-size:0.85em;
          background:${berardOn ? 'var(--primary,#e02020)' : '#888'}; color:#fff;">
          ${berardOn ? 'BE' : 'KI'}
        </span>
      </div>
      <div>
        <strong>Notch szűrők:</strong>
        ${activeNotch.length === 0
          ? `<span style="margin-left:0.4rem; color:var(--muted);">nincs aktív</span>`
          : activeNotch.map(hz =>
              `<span style="margin-left:0.3rem; padding:0.15rem 0.5rem; border-radius:4px;
                font-size:0.85em; background:#1a6fdb; color:#fff;">
                ${hz < 1000 ? hz : (hz===1500?'1.5k':Math.round(hz/1000)+'k')} Hz
               </span>`).join('')
        }
      </div>
      <div>
        <strong>Lejátszás:</strong>
        <span style="margin-left:0.4rem;">
          ${audio.playing
            ? (audio.paused ? '⏸ Szünet' : `▶ Fut | L:${audio.vol_l}%  R:${audio.vol_r}%`)
            : '⏹ Nincs'}
        </span>
      </div>
    </div>`;

  // --- Kliensek tábla ---
  if (!data.clients || data.clients.length === 0) {
    clientsBody.innerHTML = `<p style="padding:1rem; color:var(--muted);">Nincs kliens az eszközön.</p>`;
    return;
  }

  function epochToDate(epoch) {
    if (!epoch) return '–';
    const d = new Date(epoch * 1000);
    return d.toLocaleDateString('hu-HU', {year:'numeric',month:'2-digit',day:'2-digit'});
  }
  function epochToDateTime(epoch) {
    if (!epoch) return '–';
    const d = new Date(epoch * 1000);
    return d.toLocaleString('hu-HU', {
      year:'numeric', month:'2-digit', day:'2-digit',
      hour:'2-digit', minute:'2-digit'
    });
  }
  function nextBlockLabel(log) {
    const done = log.last_completed_block || 0;
    if (done >= 20) return `<span style="color:green; font-weight:600;">✓ Befejezett</span>`;
    return `${done+1} / 20`;
  }
  function volOffsetLabel(log) {
    const v = log.volume_offset_db_x10 || 0;
    if (v === 0) return '±0 dB';
    return `${v > 0 ? '+' : ''}${(v/10).toFixed(1)} dB`;
  }

  const rows = data.clients.map(c => {
    const log = c.log || {};
    const isActive = c.active;
    return `<tr style="${isActive ? 'background:rgba(224,32,32,0.07); font-weight:600;' : ''}">
      <td>${isActive ? '▶ ' : ''}${c.name}</td>
      <td style="text-align:center;">${epochToDate(log.activated_epoch)}</td>
      <td style="text-align:center; ${(log.last_completed_block>=20)?'color:green;':''}">
        ${log.last_completed_block || 0} / 20
      </td>
      <td style="text-align:center;">${nextBlockLabel(log)}</td>
      <td style="text-align:center;">${log.blocks_on_last_day || 0}</td>
      <td style="text-align:center;">${volOffsetLabel(log)}</td>
      <td style="text-align:center; font-size:0.85em; color:var(--muted);">${epochToDateTime(log.last_block_timestamp)}</td>
    </tr>`;
  }).join('');

  clientsBody.innerHTML = `
    <div style="overflow-x:auto;">
      <table role="grid" style="margin:0; font-size:0.9em;">
        <thead>
          <tr>
            <th>Kliens</th>
            <th style="text-align:center;">Aktiválva</th>
            <th style="text-align:center;">Befejezett</th>
            <th style="text-align:center;">Következő</th>
            <th style="text-align:center;">Ma elvégzett</th>
            <th style="text-align:center;">Hangerő offset</th>
            <th style="text-align:center;">Utolsó blokk</th>
          </tr>
        </thead>
        <tbody>${rows}</tbody>
      </table>
    </div>`;
}

async function downloadLog() {
  // A letöltés most a /api/logs/all JSON-t menti CSV-ként
  try {
    const _r = await fetch('/api/logs/all', {cache:'no-store'}); const data = _r.ok ? await _r.json() : null;
    if (!data || !data.clients) { alert('Nem sikerült betölteni'); return; }
    const lines = ['Kliens;Aktiválva;Befejezett blokk;Hangerő offset;Utolsó blokk ideje'];
    for (const c of data.clients) {
      const log = c.log || {};
      const act = log.activated_epoch ? new Date(log.activated_epoch*1000).toLocaleDateString('hu-HU') : '';
      const last = log.last_block_timestamp ? new Date(log.last_block_timestamp*1000).toLocaleString('hu-HU') : '';
      const voff = ((log.volume_offset_db_x10 || 0) / 10).toFixed(1);
      lines.push(`${c.name};${act};${log.last_completed_block||0};${voff} dB;${last}`);
    }
    const blob = new Blob([lines.join('\n')], { type: 'text/csv;charset=utf-8;' });
    const link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = 'ait-go-training-log.csv';
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);
  } catch(e) {
    alert('Letöltési hiba: ' + e.message);
  }
}

async function clearLog() {
  // Ez a funkció most nem releváns (tréning logot nem törlünk összesen)
  alert('A tréning haladás törlése a Kliensek oldalon, a kliens szerkesztésén belül lehetséges.');
}


// -----------------------------------------------------------------------------
// FEJHALLGATÓ KALIBRÁCIÓ + TESZTLEJÁTSZÁS
// -----------------------------------------------------------------------------

// Kimeneti hangerő beállítása (0–100%) az /api/output végponton keresztül
// Kimeneti hangerő beállítása (0–100%) kifejezetten kalibrációhoz / teszthez
// Kimeneti hangerő beállítása (0–100%) kifejezetten kalibrációhoz / teszthez
function setOutputVolume(percent) {
  percent = parseInt(percent, 10);
  if (isNaN(percent)) return;
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;

  // ✅ FONTOS: ne nyúljon bele futó tréningbe / ne küldjön page-loadkor
  if (!g_allowLiveOutputVolume) {
    console.log('[CALIB] setOutputVolume blocked (page init / no active test/calib):', percent);
    return;
  }

  fetch('/api/output', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ percent, allow_during_playback: true })
  }).catch(e => console.warn('POST /api/output failed', e));
}

// A kalibrációs oldal csúszkája alapból NE nyúljon bele a futó terápiás lejátszásba.
// Csak akkor engedjük a "live" kimeneti hangerő állítást, ha ténylegesen teszt
// lejátszás / kalibráció fut.
let g_allowLiveOutputVolume = false;




// dB → % leképezés a kalibrációs adatok alapján (lineáris interpoláció a mért pontok között)
function getPercentForDb(targetDb) {
  targetDb = parseFloat(targetDb);
  if (isNaN(targetDb)) return NaN;

  // Ha nincs kalibráció, fallback: 40–85 dB → 0–100 %
  if (!calibrationData || calibrationData.length === 0) {
    const MIN_DB = 40;
    const MAX_DB = 85;
    if (targetDb <= MIN_DB) return 0;
    if (targetDb >= MAX_DB) return 100;
    return ((targetDb - MIN_DB) / (MAX_DB - MIN_DB)) * 100;
  }

  const data = calibrationData.slice().sort((a, b) => a.db - b.db);

  if (targetDb <= data[0].db) return data[0].percent;
  if (targetDb >= data[data.length - 1].db) return data[data.length - 1].percent;

  for (let i = 0; i < data.length - 1; i++) {
    const d1 = data[i];
    const d2 = data[i + 1];
    if (targetDb >= d1.db && targetDb <= d2.db) {
      const ratio = (targetDb - d1.db) / (d2.db - d1.db);
      return d1.percent + ratio * (d2.percent - d1.percent);
    }
  }

  return data[data.length - 1].percent;
}

// Teszt fehérzaj indítása a kalibrációs fehérzaj fájllal
// Teszt fehérzaj indítása a kalibrációs fehérzaj fájllal
// Régi függvények megtartva kompatibilitáshoz – az új setupCalibrationTestControls() kezeli ezeket
function startTestWhiteNoise() {
  // Az új rendszerben a 'toggle-pink-noise' action kezeli
  const btn = document.getElementById('btn-pink-noise');
  if (btn) btn.click();
}

function startTestMusic() {
  // Az új rendszerben a 'music-play-toggle' action kezeli
  const btn = document.getElementById('btn-music-play');
  if (btn && g_testMode !== 'music') btn.click();
}

// Lejátszás leállítása (fehérzaj + teszt zene) – CSAK ha nem tréning fut!
function stopTestPlayback() {
  if (isTherapyPlaybackActive) {
    isTestPlaybackActive = false;
    g_allowLiveOutputVolume = false;
    return;
  }
  isTestPlaybackActive = false;
  g_allowLiveOutputVolume = false;
  if (typeof g_testMode !== 'undefined') g_testMode = null;

  fetch('/api/calibration/stop', { method: 'POST' })
    .catch(e => console.warn('POST /api/calibration/stop failed', e));
}



// Fejhallgató meta adatok – eszközre mentve (/api/calibration/meta)
// localStorage csak gyorsítótárként – az eszköz az elsődleges forrás
const HP_INFO_STORAGE_KEY = 'aitgo_hp_info';

function loadHpInfoCached() {
  try {
    const raw = localStorage.getItem(HP_INFO_STORAGE_KEY);
    return raw ? JSON.parse(raw) : { type: '', serial: '', notes: '' };
  } catch (_) { return { type: '', serial: '', notes: '' }; }
}

function loadHpInfo() {
  // Szinkron visszatér a cache-ből; async betöltés a loadCalibrationFromDevice()-ben
  return loadHpInfoCached();
}

async function saveHpInfo() {
  try {
    const type   = (document.getElementById('hp-type')   || {}).value || '';
    const serial = (document.getElementById('hp-serial') || {}).value || '';
    const notes  = (document.getElementById('hp-notes')  || {}).value || '';
    const meta = { type, serial, notes };
    // 1) lokális cache azonnal
    localStorage.setItem(HP_INFO_STORAGE_KEY, JSON.stringify(meta));
    // 2) eszközre aszinkron (nem blokkoló)
    fetch('/api/calibration/meta', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(meta)
    }).catch(e => console.warn('[HP META] save failed', e));
  } catch (_) {}
}

// Kalibrációs oldal fő render
function renderCalibrationPage() {
  const contentArea = document.getElementById('content-area');
  const t = getText;
  const hp = loadHpInfo();
  const therapyActive = isTherapyPlaybackActive;

  contentArea.innerHTML = `
    <div class="page calibration-page">

      ${therapyActive ? `
      <div style="background:#fde8e8; border:1px solid #e53e3e; border-radius:6px;
                  padding:0.75rem 1rem; margin-bottom:1rem; display:flex;
                  align-items:center; gap:0.6rem; font-weight:600; color:#c53030;">
        ${t('calib_training_active_warning')}
      </div>` : ''}

      <header class="page-header">
        <h2>${t('calib_title')}</h2>
        <p>${t('calib_instructions')}</p>
      </header>

      <!-- Fejhallgató adatok kártya -->
      <section class="card" style="margin-bottom:1rem;">
        <header class="card-header">
          <h3>${t('calib_hp_section_title')}</h3>
        </header>
        <div class="card-body">
          <div style="display:grid; grid-template-columns:1fr 1fr 1fr; gap:0.75rem;">
            <label style="display:flex; flex-direction:column; gap:0.25rem;">
              <span style="font-size:0.85em; font-weight:600;">${t('calib_hp_type_label')}</span>
              <input type="text" id="hp-type" value="${hp.type}"
                     placeholder="${t('calib_hp_type_placeholder')}"
                     style="width:100%;" oninput="saveHpInfo()">
            </label>
            <label style="display:flex; flex-direction:column; gap:0.25rem;">
              <span style="font-size:0.85em; font-weight:600;">${t('calib_hp_serial_label')}</span>
              <input type="text" id="hp-serial" value="${hp.serial}"
                     placeholder="${t('calib_hp_serial_placeholder')}"
                     style="width:100%;" oninput="saveHpInfo()">
            </label>
            <label style="display:flex; flex-direction:column; gap:0.25rem;">
              <span style="font-size:0.85em; font-weight:600;">${t('calib_hp_notes_label')}</span>
              <input type="text" id="hp-notes" value="${hp.notes}"
                     placeholder="${t('calib_hp_notes_placeholder')}"
                     style="width:100%;" oninput="saveHpInfo()">
            </label>
          </div>
        </div>
      </section>

      <!-- Kalibráció kártya -->
      <section class="card">
        <header class="card-header">
          <h3>${t('calib_step_title')}</h3>
          <p>${t('calibration_subtitle')}</p>
        </header>
        <div class="card-body">
          <div class="calib-controls"
               style="margin-bottom:1rem; display:flex; flex-wrap:wrap; gap:0.5rem; align-items:center;">
            <button class="btn" data-action="start-calibration" ${therapyActive ? 'disabled' : ''}>
              ${t('calib_start_btn')}
            </button>
          </div>
          <div id="calib-workspace" class="calib-workspace"></div>
        </div>
      </section>

      <!-- Teszt lejátszás kártya -->
      <section class="card">
        <header class="card-header">
          <h3>${t('calibration_test_section_title')}</h3>
          <p>Kalibrációs görbe alapú hangerő-ellenőrzés és tesztlejátszás</p>
        </header>
        <div class="card-body">

          <!-- Hangerő csúszka: 1-40 skála, alatta dB -->
          <div class="form-row" style="margin-bottom:1rem;">
            <label style="font-weight:600;">${t('test_volume_scale_label')}</label>
            <div style="display:flex; align-items:center; gap:0.75rem; margin-top:0.4rem;">
              <input type="range" id="test-volume" min="1" max="40" value="10"
                     style="flex:1;">
              <div style="text-align:center; min-width:5rem;">
                <div style="font-size:1.5rem; font-weight:700; line-height:1;" id="test-vol-display-40">10</div>
                <div style="font-size:0.8rem; color:var(--text-muted);" id="test-vol-display-db">55 dB</div>
              </div>
            </div>
            <p class="helper-text" style="margin-top:0.3rem;">
              Max: 40 (85 dB) · Az eszköz soha nem lépi túl a 85 dB-es biztonsági korlátot.
            </p>
          </div>

          <!-- Berard szűrő + Notch -->
          <div class="form-row" style="margin-bottom:0.75rem; padding:0.6rem; background:var(--bg-card-alt,#f8f9fa); border-radius:6px; border:1px solid var(--border);">
            <label style="display:flex; align-items:center; gap:0.5rem; cursor:pointer; margin-bottom:0.4rem;">
              <input type="checkbox" id="alt-filters-enabled" checked>
              <span style="font-weight:600;">${t('alt_filters_enabled_label')}</span>
            </label>
            <p class="helper-text" style="margin-top:0.15rem; margin-bottom:0.6rem;">${t('alt_filters_enabled_hint')}</p>
            <label style="font-weight:600; display:block; margin-bottom:0.35rem;">${t('notch_filter_label')}</label>
            <div id="notch-filter-grid" style="display:flex; flex-wrap:wrap; gap:0.4rem; margin-bottom:0.3rem;">
              ${[750,1000,1500,2000,3000,4000,8000].map(hz =>
                `<label style="display:flex;align-items:center;gap:0.3rem;padding:0.25rem 0.5rem;border:1px solid var(--border);border-radius:4px;cursor:pointer;font-size:0.88em;">
                  <input type="checkbox" class="notch-cb" data-hz="${hz}">
                  <span>${hz<1000?hz:(hz===1500?'1.5k':Math.round(hz/1000)+'k')} Hz</span>
                </label>`).join('')}
            </div>
            <p class="helper-text">${t('notch_filter_hint')}</p>
          </div>

          <!-- Lejátszás vezérlők -->
          <div style="display:grid; grid-template-columns:1fr 1fr; gap:0.6rem; margin-bottom:0.6rem;">

            <!-- Bal oszlop: zajforrások + sweep -->
            <div style="display:flex; flex-direction:column; gap:0.4rem;">
              <button class="btn" id="btn-pink-noise" data-action="toggle-pink-noise"
                      style="justify-content:center;">
                🎵 ${t('test_pink_noise_btn')}
              </button>
              <button class="btn" id="btn-sweep" data-action="toggle-sweep"
                      style="justify-content:center;">
                📈 ${t('test_sweep_btn')}
              </button>
              <button class="btn" id="btn-channel-check" data-action="start-channel-check"
                      style="justify-content:center;">
                🎧 ${t('test_channel_check_btn')}
              </button>
            </div>

            <!-- Jobb oszlop: zenelejátszó -->
            <div style="border:1px solid var(--border); border-radius:8px; padding:0.6rem; display:flex; flex-direction:column; gap:0.4rem;">
              <div id="test-music-title" style="font-size:0.82em; color:var(--text-muted); min-height:1.2em; overflow:hidden; text-overflow:ellipsis; white-space:nowrap; text-align:center;">
                —
              </div>
              <div style="display:flex; align-items:center; justify-content:center; gap:0.3rem;">
                <button class="btn secondary" data-action="music-prev" style="padding:0.3rem 0.6rem; min-width:2.2rem;">⏮</button>
                <button class="btn" id="btn-music-play" data-action="music-play-toggle" style="padding:0.3rem 0.8rem; min-width:3rem;">▶</button>
                <button class="btn secondary" data-action="music-next" style="padding:0.3rem 0.6rem; min-width:2.2rem;">⏭</button>
              </div>
              <div style="font-size:0.78em; color:var(--text-muted); text-align:center;" id="test-music-index">—</div>
            </div>
          </div>

          <!-- Leállítás -->
          <button class="btn secondary" data-action="test-stop" style="width:100%;">
            ⏹ ${t('test_stop_btn')}
          </button>

          <!-- Csatorna ellenőrzés státusz -->
          <div id="channel-check-status" style="display:none; margin-top:0.6rem;
               background:#e8f4fd; border:1px solid #90cdf4; border-radius:6px;
               padding:0.5rem 0.75rem; font-size:0.9em; text-align:center;">
          </div>

        </div>
      </section>

      <div id="calib_success_notification" class="toast hidden">
        <span>${t('calib_success_notification')}</span>
      </div>
    </div>
  `;

  if (!isTestPlaybackActive) {
    currentCalibStepIndex = CALIB_STEPS.length;
  }
  renderCalibWorkspace();
  setupCalibrationTestControls();
  // Sorba állított API hívások - ne terheljük egyszerre a szervert
  (async () => {
    await new Promise(r => setTimeout(r, 100));
    await setupAltFiltersToggle();
    await new Promise(r => setTimeout(r, 80));
    await setupNotchFiltersToggle();
    await new Promise(r => setTimeout(r, 80));
    await loadCalibrationFromDevice();
  })();
}

function setupAltFiltersToggle() {
  const cb = document.getElementById('alt-filters-enabled');
  if (!cb) return;

  // betöltés
  fetch('/api/audiofilters')
    .then(r => r.json())
    .then(j => {
      if (typeof j.alt_filters_enabled === 'boolean') cb.checked = j.alt_filters_enabled;
    })
    .catch(e => console.warn('GET /api/audiofilters failed', e));

  cb.addEventListener('change', () => {
    fetch('/api/audiofilters', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ alt_filters_enabled: cb.checked })
    }).catch(e => console.warn('POST /api/audiofilters failed', e));
  });
}

// Notch szűrő valós idejű vezérlés (kalibrációs oldal)
function setupNotchFiltersToggle() {
  const cbs = document.querySelectorAll('#notch-filter-grid .notch-cb');
  if (!cbs.length) return;

  // Firmware sorrend: 0:1000, 1:1500, 2:2000, 3:3000, 4:4000, 5:8000, 6:750
  const DEVICE_FREQS = [1000, 1500, 2000, 3000, 4000, 8000, 750];

  function getFiltersArray() {
    const f = new Array(7).fill(false);
    cbs.forEach(cb => {
      const hz = parseInt(cb.dataset.hz, 10);
      const idx = DEVICE_FREQS.indexOf(hz);
      if (idx >= 0) f[idx] = cb.checked;
    });
    return f;
  }

  function sendNotch() {
    fetch('/api/notch', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ filters: getFiltersArray() })
    }).catch(e => console.warn('POST /api/notch failed', e));
  }

  // Betöltés az eszközről
  fetch('/api/notch')
    .then(r => r.json())
    .then(j => {
      if (j.filters && j.filters.length === 7) {
        cbs.forEach(cb => {
          const hz = parseInt(cb.dataset.hz, 10);
          const idx = DEVICE_FREQS.indexOf(hz);
          if (idx >= 0) cb.checked = !!j.filters[idx];
        });
      }
    })
    .catch(e => console.warn('GET /api/notch failed', e));

  cbs.forEach(cb => cb.addEventListener('change', sendNotch));
}



// Kalibráció indítása – fehérzaj elindítása + első lépés kirajzolása
function startCalibration() {
  currentCalibStepIndex = 0;
  calibrationData = [];

  const firstPercent = CALIB_STEPS[0];
  g_allowLiveOutputVolume = true;
  setOutputVolume(firstPercent);

  // POST /api/calibration/start: a backend megkeresi az SD-n lévő zajfájlt automatikusan
  fetch('/api/calibration/start', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: '{}'
  }).then(r => r.json())
    .then(j => {
      if (!j.ok) {
        console.warn('[CALIB] Noise file not found:', j);
        alert('Hiba: zajfájl nem található az SD kártyán!\n\nEllenőrizze a /pinknoise/ vagy /whitenoise/ könyvtárat.');
      } else {
        console.log('[CALIB] Noise playing:', j.file);
      }
    })
    .catch(e => console.warn('[CALIB] /api/calibration/start failed', e));

  renderCalibWorkspace();
}

// Egy lépés rögzítése (aktuális % + mért dB)
function recordCalibStep() {
  const measuredDbInput = document.getElementById('db-input');
  const measuredDb = parseFloat(measuredDbInput.value);
  if (isNaN(measuredDb)) {
    alert("Kérlek, adj meg egy érvényes számot!");
    return;
  }

  const percent = CALIB_STEPS[currentCalibStepIndex];

  // Ha már van mérés ehhez a %-hoz, frissítjük, különben hozzáadjuk
  const existingIdx = calibrationData.findIndex(d => d.percent === percent);
  if (existingIdx >= 0) {
    calibrationData[existingIdx].db = measuredDb;
  } else {
    calibrationData.push({ percent, db: measuredDb });
  }

  if (currentCalibStepIndex < CALIB_STEPS.length - 1) {
    // Következő pontra lépünk, hangerőt is beállítjuk
    currentCalibStepIndex++;
    const nextPercent = CALIB_STEPS[currentCalibStepIndex];
    setOutputVolume(nextPercent);
  } else {
    // Utolsó pont után: kalibrációs fehérzaj leállítása
    // és "befejezett" állapotba lépünk, hogy megjelenjen a Mentés gomb
    fetch('/api/stop').catch(e => console.warn('GET /api/stop (calib end) failed', e));
    currentCalibStepIndex = CALIB_STEPS.length;
  }

  renderCalibWorkspace();
}


// Kalibrációs adatok mentése a firmware felé
async function saveCalibration() {
  try {
    // Kalibrációs görbe + fejhallgató meta mentése párhuzamosan
    const type   = (document.getElementById('hp-type')   || {}).value || '';
    const serial = (document.getElementById('hp-serial') || {}).value || '';
    const notes  = (document.getElementById('hp-notes')  || {}).value || '';
    const meta   = { type, serial, notes };

    const [calibResp, metaResp] = await Promise.all([
      fetch('/api/calibration', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(calibrationData)
      }),
      fetch('/api/calibration/meta', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(meta)
      })
    ]);

    if (!calibResp.ok) throw new Error('HTTP ' + calibResp.status);

    // Cache frissítése
    try { localStorage.setItem(HP_INFO_STORAGE_KEY, JSON.stringify(meta)); } catch(_) {}

    showNotification('calib_success_notification');
    renderCalibrationPage();
  } catch (e) {
    console.error('Hiba a kalibráció mentésekor:', e);
    alert('Hiba a kalibráció mentésekor.');
  }
}

// Elmentett kalibrációs görbe betöltése az eszközről
async function loadCalibrationFromDevice() {
  // Párhuzamosan töltjük a kalibrációs görbét és a fejhallgató meta adatokat
  const [calibRes, metaRes] = await Promise.allSettled([
    fetch('/api/calibration'),
    fetch('/api/calibration/meta')
  ]);

  // --- Fejhallgató meta betöltése ---
  if (metaRes.status === 'fulfilled' && metaRes.value.ok) {
    try {
      const meta = await metaRes.value.json();
      if (meta && typeof meta === 'object') {
        // Cache frissítése
        localStorage.setItem(HP_INFO_STORAGE_KEY, JSON.stringify({
          type:   meta.type   || '',
          serial: meta.serial || '',
          notes:  meta.notes  || ''
        }));
        // Ha a mezők épp láthatók, frissítjük őket
        const elType   = document.getElementById('hp-type');
        const elSerial = document.getElementById('hp-serial');
        const elNotes  = document.getElementById('hp-notes');
        if (elType   && !elType.value)   elType.value   = meta.type   || '';
        if (elSerial && !elSerial.value) elSerial.value = meta.serial || '';
        if (elNotes  && !elNotes.value)  elNotes.value  = meta.notes  || '';
      }
    } catch (_) {}
  }

  // --- Kalibrációs görbe betöltése ---
  try {
    if (calibRes.status !== 'fulfilled' || !calibRes.value.ok) {
      console.warn('GET /api/calibration failed');
      return;
    }

    const data = await calibRes.value.json();

    if (!Array.isArray(data) || data.length === 0) {
      console.log('[CALIB] Nincs mentett kalibráció a készüléken.');
      return;
    }

    calibrationData = data
      .map(p => ({
        percent: Number(p.percent),
        db: Number(p.db)
      }))
      .filter(p => !isNaN(p.percent) && !isNaN(p.db))
      .sort((a, b) => a.percent - b.percent);

    if (typeof CALIB_STEPS !== 'undefined') {
      currentCalibStepIndex = CALIB_STEPS.length;
    }

    console.log('[CALIB] Betöltött kalibráció:', calibrationData);
    renderCalibWorkspace();
  } catch (err) {
    console.warn('Error loading calibration from device:', err);
  }
}


// Kalibrációs munkaterület (aktuális lépés + táblázat + grafikon)
function renderCalibWorkspace() {
  const workspace = document.getElementById('calib-workspace');
  if (!workspace) return;

  let tableRows = calibrationData
    .map(data => `<tr><td>${data.percent}%</td><td>${data.db} dB</td></tr>`)
    .join('');

  let resultTableHTML = `
    <table role="grid">
      <thead>
        <tr>
          <th>${getText('calib_table_header_percent')}</th>
          <th>${getText('calib_table_header_db')}</th>
        </tr>
      </thead>
      <tbody>${tableRows}</tbody>
    </table>`;

  if (currentCalibStepIndex < CALIB_STEPS.length) {
    const currentPercent = CALIB_STEPS[currentCalibStepIndex];

    // aktuális lépés hangerő beállítása – csak aktív kalibráció/teszt alatt
    if (g_allowLiveOutputVolume) setOutputVolume(currentPercent);

    workspace.innerHTML = `
      <div class="grid">
        <article>
          <header>
            <strong>${getText('calib_step_title')} ${currentCalibStepIndex + 1}/${CALIB_STEPS.length}</strong>
          </header>
          <h3>${getText('calib_volume_level')}: ${currentPercent}%</h3>
          <label for="db-input">${getText('calib_measured_db')}</label>
          <input type="number" id="db-input" name="db-input" placeholder="pl. 75" required>
          <button class="btn" data-action="record-calib-step">${getText('calib_record_btn')}</button>
        </article>
        <article>
          ${resultTableHTML}
        </article>
      </div>`;

    const input = document.getElementById('db-input');
    if (input) input.focus();
  } else {
    // Befejezett kalibráció: táblázat bal (30%) | grafikon jobb (70%) + gombok alul
    const hp = loadHpInfo();
    const hpBadge = hp.type
      ? `<span style="font-size:0.82em; color:var(--pico-muted-color,#666); margin-left:0.5rem;">
           🎧 ${hp.type}${hp.serial ? ' · ' + hp.serial : ''}
         </span>`
      : '';

    let resultRows = calibrationData
      .map(p => `
        <tr>
          <td style="text-align:center;">${p.percent}&thinsp;%</td>
          <td style="text-align:center; font-weight:600;">${p.db.toFixed ? p.db.toFixed(1) : p.db}&thinsp;dB</td>
        </tr>
      `)
      .join('');

    workspace.innerHTML = `
      <div style="margin-bottom:0.5rem; display:flex; align-items:baseline; gap:0.4rem;">
        <h3 style="margin:0;">${getText('calib_complete_title')}</h3>
        ${hpBadge}
      </div>
      <p style="margin-top:0; margin-bottom:0.75rem; font-size:0.9em; color:var(--pico-muted-color,#555);">
        ${getText('calib_complete_text')}
      </p>

      <!-- Táblázat + grafikon egymás mellett -->
      <div style="display:grid; grid-template-columns:minmax(160px,30%) 1fr; gap:1rem; align-items:start;">

        <!-- Bal: kompakt táblázat -->
        <div>
          <table class="calib-results" style="width:100%; font-size:0.88em; border-collapse:collapse;">
            <thead>
              <tr style="background:var(--table-head-bg,#f0f4f8);">
                <th style="padding:0.3rem 0.5rem; text-align:center; white-space:nowrap;">
                  ${getText('calib_table_header_percent')}
                </th>
                <th style="padding:0.3rem 0.5rem; text-align:center; white-space:nowrap;">
                  ${getText('calib_table_header_db')}
                </th>
              </tr>
            </thead>
            <tbody>${resultRows}</tbody>
          </table>
        </div>

        <!-- Jobb: grafikon -->
        <div style="display:flex; flex-direction:column; align-items:stretch;">
          <canvas id="calib-graph"
                  style="width:100%; height:260px; border:1px solid var(--border,#e0e0e0);
                         border-radius:6px; background:#fff;">
          </canvas>
        </div>
      </div>

      <!-- Gombok -->
      <div class="calib-actions" style="margin-top:1rem; display:flex; gap:0.5rem; flex-wrap:wrap;">
        <button class="btn primary" data-action="save-calibration">
          ${getText('calib_finish_btn')}
        </button>
        <button class="btn secondary" data-action="start-calibration">
          ${getText('calib_start_btn')}
        </button>
      </div>
    `;

    // Canvas méret beállítása a tényleges megjelenítési méretre (HiDPI-kompatibilis)
    const canvas = document.getElementById('calib-graph');
    if (canvas) {
      const dpr = window.devicePixelRatio || 1;
      const rect = canvas.getBoundingClientRect();
      canvas.width  = Math.round((rect.width  || 400) * dpr);
      canvas.height = Math.round((rect.height || 260) * dpr);
      const ctx = canvas.getContext('2d');
      ctx.scale(dpr, dpr);
    }
    drawCalibrationGraph(calibrationData);
  }
}



// Egyszerű %-dB grafikon kirajzolása canvasra
function drawCalibrationGraph(data) {
  const canvas = document.getElementById('calib-graph');
  if (!canvas || !canvas.getContext) return;
  const ctx = canvas.getContext('2d');

  const dpr = window.devicePixelRatio || 1;
  const w = canvas.width  / dpr;
  const h = canvas.height / dpr;

  ctx.clearRect(0, 0, w, h);
  if (!data || data.length === 0) return;

  const paddingLeft = 44, paddingRight = 14, paddingTop = 14, paddingBottom = 32;
  const ys = data.map(d => d.db);
  let minY = Math.floor(Math.min(...ys) - 3);
  let maxY = Math.ceil(Math.max(...ys) + 3);
  const plotW = w - paddingLeft - paddingRight;
  const plotH = h - paddingTop - paddingBottom;

  const xToPx = x => paddingLeft + (x / 100) * plotW;
  const yToPx = y => paddingTop + plotH - ((y - minY) / (maxY - minY)) * plotH;

  // Háttér
  ctx.fillStyle = '#ffffff';
  ctx.fillRect(0, 0, w, h);

  // Rács + Y skála
  ctx.font = '11px sans-serif';
  const ySteps = Math.max(3, Math.min(8, Math.round((maxY - minY) / 5)));
  for (let i = 0; i <= ySteps; i++) {
    const yVal = minY + i * (maxY - minY) / ySteps;
    const yPx  = yToPx(yVal);
    ctx.fillStyle = '#666';
    ctx.textAlign = 'right';
    ctx.fillText(yVal.toFixed(0), paddingLeft - 5, yPx + 4);
    ctx.strokeStyle = '#eeeeee';
    ctx.lineWidth = 0.8;
    ctx.beginPath(); ctx.moveTo(paddingLeft, yPx); ctx.lineTo(paddingLeft + plotW, yPx); ctx.stroke();
  }

  // X skála
  ctx.textAlign = 'center';
  [20,30,40,50,60,70,80,90,100].forEach(t => {
    const xPx = xToPx(t);
    ctx.fillStyle = '#666';
    ctx.fillText(String(t), xPx, paddingTop + plotH + 18);
    ctx.strokeStyle = '#f0f0f0';
    ctx.lineWidth = 0.8;
    ctx.beginPath(); ctx.moveTo(xPx, paddingTop); ctx.lineTo(xPx, paddingTop + plotH); ctx.stroke();
  });

  // Tengelyek
  ctx.strokeStyle = '#aaa';
  ctx.lineWidth = 1.5;
  ctx.beginPath();
  ctx.moveTo(paddingLeft, paddingTop);
  ctx.lineTo(paddingLeft, paddingTop + plotH);
  ctx.lineTo(paddingLeft + plotW, paddingTop + plotH);
  ctx.stroke();

  // Tengely feliratok
  ctx.fillStyle = '#999';
  ctx.font = '10px sans-serif';
  ctx.textAlign = 'center';
  ctx.fillText('%', paddingLeft + plotW / 2, h - 4);
  ctx.save();
  ctx.translate(11, paddingTop + plotH / 2);
  ctx.rotate(-Math.PI / 2);
  ctx.fillText('dB', 0, 0);
  ctx.restore();

  const sorted = data.slice().sort((a, b) => a.percent - b.percent);

  // Area fill
  ctx.beginPath();
  sorted.forEach((d, i) => { const x = xToPx(d.percent), y = yToPx(d.db); i === 0 ? ctx.moveTo(x,y) : ctx.lineTo(x,y); });
  ctx.lineTo(xToPx(sorted[sorted.length-1].percent), paddingTop + plotH);
  ctx.lineTo(xToPx(sorted[0].percent), paddingTop + plotH);
  ctx.closePath();
  ctx.fillStyle = 'rgba(0,122,204,0.10)';
  ctx.fill();

  // Vonal
  ctx.strokeStyle = '#007acc';
  ctx.lineWidth = 2.5;
  ctx.lineJoin = 'round';
  ctx.beginPath();
  sorted.forEach((d, i) => { const x = xToPx(d.percent), y = yToPx(d.db); i === 0 ? ctx.moveTo(x,y) : ctx.lineTo(x,y); });
  ctx.stroke();

  // Pontok (fehér mag + kék kör)
  sorted.forEach(d => {
    const x = xToPx(d.percent), y = yToPx(d.db);
    ctx.beginPath(); ctx.arc(x, y, 4, 0, Math.PI*2);
    ctx.fillStyle = '#ffffff'; ctx.fill();
    ctx.strokeStyle = '#007acc'; ctx.lineWidth = 2; ctx.stroke();
  });
}

// --- CLIENT DATASHEET & SUB-COMPONENTS ---
// --- CLIENT DATASHEET & SUB-COMPONENTS ---
const createSingleAudiogramHTML = (side, data) => {
  const freqLabelsHTML = AUDIOGRAM_FREQUENCIES.map(f => `<th>${f < 1000 ? f + ' Hz' : f/1000 + 'kHz'}</th>`).join('');
  const inputsHTML = data.map((val, i) => `
    <td>
      <div class="stepper-input vertical">
        <button type="button" class="stepper-btn stepper-up" aria-label="Érték növelése">
          <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"><polyline points="18 15 12 9 6 15"></polyline></svg>
        </button>
        <input type="number" min="-10" max="120" step="5" value="${val}" id="audiogram-${side}-${i}" name="audiogram-${side}-${i}" data-side="${side}" data-index="${i}">
        <button type="button" class="stepper-btn stepper-down" aria-label="Érték csökkentése">
          <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"><polyline points="6 9 12 15 18 9"></polyline></svg>
        </button>
      </div>
    </td>`).join('');
  return `
    <div class="audiogram-wrapper">
      <h4>${getText(side === 'l' ? 'left_ear' : 'right_ear')}</h4>
      <div class="audiogram-chart"><canvas id="audiogram-canvas-${side}"></canvas></div>
      <div class="audiogram-inputs-container">
        <h6>${getText('audiogram_input_title')}</h6>
        <table class="audiogram-input-table">
          <thead><tr>${freqLabelsHTML}</tr></thead>
          <tbody><tr>${inputsHTML}</tr></tbody>
        </table>
      </div>
    </div>`;
};

function createBasicInfoHTML(client) {
  return `
  <section>
    <h3>${getText('basic_info_title')}</h3>
    <div class="grid" style="grid-template-columns: 2fr 3fr;">
      <label>${getText('name_label')}
        <input name="client-name" type="text" value="${client.name || ''}" required>
      </label>
      <div class="grid">
        <label>${getText('dob_label')}
          <input name="client-dob" type="date" value="${client.dob || ''}">
        </label>
        <label>${getText('age_label')}
          <output id="client-age-display">${getText('age_not_specified')}</output>
        </label>
      </div>
    </div>
  </section>`;
}
function createDiagnosticsHTML(client) {
  return `
  <section>
    <h3>${getText('diagnostics_title')}</h3>
    <fieldset class="grid">
      <label><input name="diag-asd" type="checkbox" ${client.diagnostics.asd ? 'checked':''}> ${getText('asd_label')}</label>
      <label><input name="diag-stuttering" type="checkbox" ${client.diagnostics.stuttering ? 'checked':''}> ${getText('stuttering_label')}</label>
      <label><input id="diag-audiogram-checkbox" name="diag-audiogram" type="checkbox" ${client.diagnostics.hasAudiogram ? 'checked':''}> ${getText('audiogram_label')}</label>
    </fieldset>
  </section>`;
}
function createAudiogramSectionHTML(client, evaluationStatusHTML) {
  return `
  <section id="audiogram-section">
    <h3>${getText('audiogram_results_title')}</h3>
    <div class="audiogram-container">
      ${createSingleAudiogramHTML('r', client.audiogram.r)}
      ${createSingleAudiogramHTML('l', client.audiogram.l)}
    </div>
    <hr>
    <h4>${getText('evaluate_title')}</h4>
    <div id="audiogram-status" style="font-size: 0.85em; line-height: 1.6; min-height: 100px;">
      ${evaluationStatusHTML}
    </div>
  </section>`;
}
function createTrainingPlanHTML(client, statusMessage) {
  const filters = FILTERS_UI;
  const planItemsHTML = client.trainings.map((sessionData, i) => {
    const volumeSummary = `<span style="color:var(--audiogram-right-color)">R:${sessionData.vr}dB</span> / <span style="color:var(--audiogram-left-color)">L:${sessionData.vl}dB</span>`;
    const activeFilters = filters
      .map((hz) => (sessionData.f[filterDeviceIdx(hz)] ? formatHzChip(hz) : null))
      .filter(Boolean)
      .join(', ');
    const filterSummary = activeFilters ? `| ${getText('filters')}: ${activeFilters}` : '';
    const filterHTML = filters
      .map((hz, uiIdx) => {
        const di = filterDeviceIdx(hz);
        return `<label><input type="checkbox" ${sessionData.f[di] ? 'checked':''} data-session-index="${i}" data-filter-index="${uiIdx}"> ${hz} Hz</label>`;
      })
      .join('');
    return `
    <div class="accordion-item">
      <div class="accordion-header">
        <span>${i + 1}. ${getText('session')}</span>
        <small class="summary-text">${volumeSummary} ${filterSummary}</small>
      </div>
      <div class="accordion-content">
        <label>${getText('volume_l')} (dB)</label>
        <div class="volume-control">
          <input type="range" min="0" max="85" value="${sessionData.vl}"><input type="number" min="0" max="85" value="${sessionData.vl}">
        </div>
        <label>${getText('volume_r')} (dB)</label>
        <div class="volume-control">
          <input type="range" min="0" max="85" value="${sessionData.vr}"><input type="number" min="0" max="85" value="${sessionData.vr}">
        </div>
        <fieldset>
          <legend>${getText('filters')}</legend>
          <div class="filter-grid">${filterHTML}</div>
        </fieldset>
      </div>
    </div>`;
  }).join('');
  return `
  <section>
    <h3>${getText('training_plan_title')}</h3>
    <div style="margin-bottom: 1.5rem;">
      <h4>${getText('plan_gen_title')}</h4>
      <div class="grid" style="grid-template-columns: repeat(auto-fit, minmax(180px, 1fr));">
        <button type="button" class="btn btn-secondary" data-action="generate-basic-plan" data-client-id="${client.id}">${getText('basic_btn')}</button>
        <button type="button" id="recommended-btn" class="btn btn-secondary" data-action="generate-recommended-plan" data-client-id="${client.id}" style="display: ${client.diagnostics.hasAudiogram ? 'inline-block' : 'none'}">${getText('recommended_btn')}</button>
      </div>
      <p><small id="recommendation-status">${statusMessage}</small></p>
    </div>
    ${planItemsHTML}
  </section>`;
}
function renderClientDatasheetPage(clientId, statusMessage = '', evaluationStatusHTML = '') {
  const isNewClient = clientId === 'new';
  let client;
  if (isNewClient) {
    if (!window.newClient) window.newClient = { id:'new', name:'', dob:'', diagnostics:{ hasAudiogram:false, asd:false, stuttering:false }, audiogram:{ l: Array(11).fill(0), r: Array(11).fill(0) }, trainings: Array.from({length:20}, () => ({vl:65, vr:65, f:Array(7).fill(false)})) };
    client = window.newClient;
  } else {
    client = mockClients.find(c => c.id == clientId);
  }
  if (!client) { renderPage('clients'); return; }
  // Normalizálás: biztosítja, hogy audiogram és f tömbök mindig helyesek
  normalizeClient(client);
  currentPage = `datasheet_${client.id}`;

  if (!isNewClient && client.diagnostics.hasAudiogram) {
    const analysis = analyzeAudiogram(client);
    evaluationStatusHTML = generateEvaluationHTML(analysis);
  }

  const contentArea = document.getElementById('content-area');
  contentArea.innerHTML = `
  <button class="btn btn-secondary back-button" onclick="renderPage('clients')">&lt; ${getText('back_btn')}</button>
  <form id="client-form" data-client-id="${client.id}" onsubmit="saveClient(event, '${isNewClient ? "new" : client.id}')">
    <article>
      <header><h2>${isNewClient ? getText('new_client_btn') : (client.name ? getText('datasheet_title') + ': ' + client.name : getText('datasheet_title'))}</h2></header>
      ${createBasicInfoHTML(client)}
      ${createDiagnosticsHTML(client)}
    </article>
    <article id="audiogram-article" style="display: ${client.diagnostics.hasAudiogram ? 'block' : 'none'}">
      ${createAudiogramSectionHTML(client, evaluationStatusHTML)}
    </article>
    <article>${createTrainingPlanHTML(client, statusMessage)}</article>
    <article>
      <div class="grid">
        <button type="submit" id="save-button" class="btn">${getText('save_btn')}</button>
        <button type="button" class="btn btn-secondary" onclick="renderPage('clients')">${getText('cancel_btn')}</button>
        ${!isNewClient ? `<button type="button" class="btn btn-danger" data-action="delete-client" data-client-id="${client.id}">${getText('delete_btn')}</button>` : ''}
      </div>
    </article>
  </form>`;
  calculateAndDisplayAge(client.dob);
  if (client.diagnostics.hasAudiogram) setTimeout(() => { drawAudiogram('l'); drawAudiogram('r'); }, 100);
  setFormClean();
}

// --- CORE LOGIC ---
function syncClientObjectWithForm(client) {
  const form = document.getElementById('client-form');
  if (!form || !client) return;
  client.name = form.elements['client-name'].value;
  client.dob = form.elements['client-dob'].value;
  client.diagnostics.asd = form.elements['diag-asd'].checked;
  client.diagnostics.stuttering = form.elements['diag-stuttering'].checked;
  client.diagnostics.hasAudiogram = form.elements['diag-audiogram'].checked;
  if (client.diagnostics.hasAudiogram) {
    if (!client.audiogram) client.audiogram = { l: Array(11).fill(0), r: Array(11).fill(0) };
    for(let i=0; i < AUDIOGRAM_FREQUENCIES.length; i++) {
      const inputL = form.elements[`audiogram-l-${i}`];
      const inputR = form.elements[`audiogram-r-${i}`];
      if (inputL) client.audiogram.l[i] = parseInt(inputL.value, 10);
      if (inputR) client.audiogram.r[i] = parseInt(inputR.value, 10);
    }
  }
}
function analyzeAudiogram(client) {
  if (!client || !client.audiogram) return;
  const rightEarData = client.audiogram.r;
  const leftEarData  = client.audiogram.l;
  const sumR = rightEarData.reduce((a, b) => a + b, 0);
  const avgR = (sumR / rightEarData.length).toFixed(1);
  const sumL = leftEarData.reduce((a, b) => a + b, 0);
  const avgL = (sumL / leftEarData.length).toFixed(1);
  const freqs = [125,250,500,750,1000,1500,2000,3000,4000,6000,8000];
  const R = {}, L = {};
  freqs.forEach((freq, index) => { R[freq] = rightEarData[index]; L[freq] = leftEarData[index]; });
  const ptaR = ((R[500]||0) + (R[1000]||0) + (R[2000]||0)) / 3;
  const ptaL = ((L[500]||0) + (L[1000]||0) + (L[2000]||0)) / 3;
  const sensitivityPointsR = rightEarData.filter(db => db < 0).length;
  const sensitivityPointsL = leftEarData.filter(db => db < 0).length;
  const medicalWarningNeeded = rightEarData.some(db => db > 25) || leftEarData.some(db => db > 25);
  const peaks = {
    R8000: R[8000] <= R[6000] - 5, L8000: L[8000] <= L[6000] - 5,
    R2000: (R[2000] <= R[1500] - 5) && (R[2000] <= R[3000] - 5), L2000: (L[2000] <= L[1500] - 5) && (L[2000] <= L[3000] - 5),
    R1500: (R[1500] <= R[1000] - 10) && (R[1500] <= R[2000] - 10), L1500: (L[1500] <= L[1000] - 10) && (L[1500] <= L[2000] - 10),
    R3000: (R[3000] <= R[2000] - 10) && (R[3000] <= R[4000] - 10), L3000: (L[3000] <= L[2000] - 10) && (L[3000] <= L[4000] - 10),
    R1000: (R[1000] <= R[750] - 10) && (R[1000] <= R[1500] - 10), L1000: (L[1000] <= L[750] - 10) && (L[1000] <= L[1500] - 10)
  };
  const rightPeakFrequencies = [];
  if (peaks.R1000) rightPeakFrequencies.push(1000);
  if (peaks.R1500) rightPeakFrequencies.push(1500);
  if (peaks.R2000) rightPeakFrequencies.push(2000);
  if (peaks.R3000) rightPeakFrequencies.push(3000);
  if (peaks.R8000) rightPeakFrequencies.push(8000);
  const leftPeakFrequencies = [];
  if (peaks.L1000) leftPeakFrequencies.push(1000);
  if (peaks.L1500) leftPeakFrequencies.push(1500);
  if (peaks.L2000) leftPeakFrequencies.push(2000);
  if (peaks.L3000) leftPeakFrequencies.push(3000);
  if (peaks.L8000) leftPeakFrequencies.push(8000);
  const hasPeakAt = { p1000: peaks.R1000 || peaks.L1000, p1500: peaks.R1500 || peaks.L1500, p2000: peaks.R2000 || peaks.L2000, p3000: peaks.R3000 || peaks.L3000, p8000: peaks.R8000 || peaks.L8000 };
  const totalPeakCount = Object.values(hasPeakAt).filter(Boolean).length;
  return { avgR, avgL, ptaR, ptaL, sensitivityPointsR, sensitivityPointsL, medicalWarningNeeded, rightPeakCount: rightPeakFrequencies.length, leftPeakCount: leftPeakFrequencies.length, rightPeakFrequencies, leftPeakFrequencies, totalPeakCount, hasPeakAt, rawPeaks: peaks };
}
function generateEvaluationHTML(analysis) {
  if (!analysis) return '';
  let evaluationHTML = '';
  const dominantEar = parseFloat(analysis.avgL) < parseFloat(analysis.avgR) ? getText('left_ear_eval') : getText('right_ear_eval');
  evaluationHTML += `<p><strong>${getText('dominance_title')}:</strong> ${dominantEar} (J: ${analysis.avgR} dB, B: ${analysis.avgL} dB)</p>`;
  const rightPeakStr = analysis.rightPeakCount > 0 ? ` (${analysis.rightPeakFrequencies.join(' Hz, ')} Hz)` : '';
  const leftPeakStr = analysis.leftPeakCount > 0 ? ` (${analysis.leftPeakFrequencies.join(' Hz, ')} Hz)` : '';
  evaluationHTML += `<p><strong>${getText('peaks_short')}:</strong> ${getText('right_ear_eval')}: ${analysis.rightPeakCount}${rightPeakStr}. ${getText('left_ear_eval')}: ${analysis.leftPeakCount}${leftPeakStr}.</p>`;
  evaluationHTML += `<p><strong>${getText('pta_title')}:</strong> ${getText('right_ear_eval')}: ${analysis.ptaR.toFixed(1)} dB, ${getText('left_ear_eval')}: ${analysis.ptaL.toFixed(1)} dB.</p>`;
  if (analysis.medicalWarningNeeded) evaluationHTML += `<p style="color:var(--danger-color); font-weight: bold; margin-top: 0.5rem;">${getText('medical_warning')}</p>`;
  return evaluationHTML;
}
function evaluateAudiogram(clientId) {
  const client = (clientId === 'new') ? window.newClient : mockClients.find(c => c.id == clientId);
  if (!client) return;
  syncClientObjectWithForm(client);
  const analysis = analyzeAudiogram(client);
  const evaluationHTML = generateEvaluationHTML(analysis);
  const statusP = document.getElementById('audiogram-status');
  if(statusP) statusP.innerHTML = evaluationHTML;
}
function generateBasicPlan(clientId) {
  const client = (clientId === 'new') ? window.newClient : mockClients.find(c => c.id == clientId);
  if (!client) return;
  syncClientObjectWithForm(client);
  const currentEvalHTML = document.getElementById('audiogram-status')?.innerHTML || '';
  client.trainings.forEach((session, index) => { session.vl = BASIC_VOLUME_SCHEDULE[index]; session.vr = BASIC_VOLUME_SCHEDULE[index]; });
  let age = 99;
  if (client.dob) {
    const birthDate = new Date(client.dob);
    if (!isNaN(birthDate.getTime())) { const ageDifMs = Date.now() - birthDate.getTime(); const ageDate = new Date(ageDifMs); age = Math.abs(ageDate.getUTCFullYear() - 1970); }
  }
  if (age <= 5 || client.diagnostics.asd) {
    client.trainings.forEach(session => { session.vl = 65; session.vr = 65; });
    console.log("--> Alapbeállítás: Kor (<=5) vagy autizmus miatt hangerő 65 dB-re állítva.");
  }
  client.trainings.forEach(session => { session.f.fill(false); });
  showNotification('basic_plan_applied');
  renderClientDatasheetPage(clientId, '', currentEvalHTML);
  setFormDirty();
}
function generateRecommendedPlan(clientId) {
  const client = (clientId === 'new') ? window.newClient : mockClients.find(c => c.id == clientId);
  if (!client) return;
  syncClientObjectWithForm(client);
  if (!client.diagnostics.hasAudiogram) { alert(getText('recommendation_requires_audiogram')); return; }
  const currentEvalHTML = document.getElementById('audiogram-status')?.innerHTML || '';
  const analysis = analyzeAudiogram(client);
  console.log(`--- "Ajánlott Beállítás" Algoritmus Indul: ${client.name} ---`);
  let volumeMessage = '';
  let stutteringMessage = '';
  client.trainings.forEach((session, index) => { session.vl = BASIC_VOLUME_SCHEDULE[index]; session.vr = BASIC_VOLUME_SCHEDULE[index]; });
  let age = 99;
  if (client.dob) {
    const birthDate = new Date(client.dob);
    if (!isNaN(birthDate.getTime())) { const ageDifMs = Date.now() - birthDate.getTime(); const ageDate = new Date(ageDifMs); age = Math.abs(ageDate.getUTCFullYear() - 1970); }
  }
  if (age <= 5 || client.diagnostics.asd) {
    client.trainings.forEach(session => { session.vl = 65; session.vr = 65; });
    volumeMessage = getText('volume_set_for_age_asd');
    console.log("--> Kor (<=5) vagy autizmus miatt hangerő 65 dB-re állítva.");
  }
  const filtersToSet = [false,false,false,false,false,false];
  const hasManualFilters = (client.trainings||[]).some(s => s && Array.isArray(s.f) && s.f.some(Boolean));
  let filterMessage = getText('no_filter_needed');
  if (analysis.totalPeakCount >= 4) {
    if (analysis.hasPeakAt.p2000 && analysis.hasPeakAt.p8000) {
      filtersToSet[2] = true; filtersToSet[5] = true;
      filterMessage = `${getText('filters_set')} 2000 Hz, 8000 Hz. ${getText('training_repeat_recommended')}`;
    }
  } else {
    if (analysis.hasPeakAt.p8000) {
      const potentialPartners = [
        { freq:2000, priority:4, score:(analysis.rawPeaks.L2000?2:0)+(analysis.rawPeaks.R2000?1:0) },
        { freq:1500, priority:3, score:(analysis.rawPeaks.L1500?2:0)+(analysis.rawPeaks.R1500?1:0) },
        { freq:3000, priority:2, score:(analysis.rawPeaks.L3000?2:0)+(analysis.rawPeaks.R3000?1:0) },
        { freq:1000, priority:1, score:(analysis.rawPeaks.L1000?2:0)+(analysis.rawPeaks.R1000?1:0) }
      ].filter(p => p.score > 0);
      if (potentialPartners.length > 0) {
        filtersToSet[5] = true;
        potentialPartners.sort((a,b) => b.score - a.score || b.priority - a.priority);
        const bestPartner = potentialPartners[0];
        const map = {1000:0,1500:1,2000:2,3000:3,4000:4,8000:5};
        filtersToSet[map[bestPartner.freq]] = true;
        filterMessage = `${getText('filters_set')} ${bestPartner.freq} Hz, 8000 Hz`;
      }
    }
  }
  if (!hasManualFilters) {
    client.trainings.forEach(session => { session.f = filtersToSet.slice(); });
  }
  if (client.diagnostics.stuttering) {
    for (let i=10;i<20;i++) client.trainings[i].vl = Math.round(client.trainings[i].vr * 0.7);
    stutteringMessage = getText('stuttering_volume_reduction');
    console.log("--> Beszédzavar miatt a 11. alkalomtól a bal hangerő csökkentve.");
  }
  const finalMessage = [volumeMessage, filterMessage, stutteringMessage].filter(Boolean).join(' ');
  showNotification('recommendation_generated');
  renderClientDatasheetPage(clientId, finalMessage, currentEvalHTML);
  setFormDirty();
}
function saveClient(event, clientId) {
  event.preventDefault();
  const isNewClient = clientId === 'new';
  let clientToSave = isNewClient ? window.newClient : mockClients.find(c => c.id == clientId);
  if (!clientToSave) return;

  syncClientObjectWithForm(clientToSave);

  const form = event.target;
  for (let i = 0; i < 20; i++) {
    const sessionContainer = form.querySelectorAll('.accordion-item')[i];
    const [vlInput, vrInput] = sessionContainer.querySelectorAll('.volume-control input[type="number"]');
    clientToSave.trainings[i].vl = parseInt(vlInput.value, 10);
    clientToSave.trainings[i].vr = parseInt(vrInput.value, 10);
    const filterCheckboxes = sessionContainer.querySelectorAll('.filter-grid input[type="checkbox"]');
    // UI checkbox order is FILTERS_UI; firmware expects FILTERS_DEVICE.
    // Start from a clean slate (7 elements for 7 possible notch freqs), then map each UI checkbox.
    clientToSave.trainings[i].f = [false,false,false,false,false,false,false];
    filterCheckboxes.forEach((cb, uiIdx) => {
      const hz = FILTERS_UI[uiIdx];
      const di = filterDeviceIdx(hz);
      clientToSave.trainings[i].f[di] = cb.checked;
    });
  }

  showNotification('save_success');

  if (isNewClient) {
    clientToSave.id = mockClients.length > 0
      ? Math.max(...mockClients.map(c => c.id)) + 1
      : 0;
    // ensure no stale cached values for a reused id (after deleting all clients)
    try { localStorage.removeItem(`client_done_${clientToSave.id}`); localStorage.removeItem(`client_eta_${clientToSave.id}`); } catch(_) {}

    mockClients.push(JSON.parse(JSON.stringify(clientToSave)));
    delete window.newClient;
    setFormClean();
    renderPage(`datasheet_${clientToSave.id}`);
  } else {
    setFormClean();
  }

  // Böngésző + eszköz szinkronja
  persistClients();
}


function deleteClient(clientId) {
  if (clientId === 'new' || !confirm(getText('delete_confirm'))) return;

  // remove per-client cached values to avoid stale done/ETA after delete + recreate
  try {
    localStorage.removeItem(`client_done_${clientId}`);
    localStorage.removeItem(`client_eta_${clientId}`);
  } catch (_) {}

  // Összehasonlítás szövegesen, hogy a "1" és 1, illetve "P1" típusú ID-k is működjenek
  mockClients = mockClients.filter(c => String(c.id) !== String(clientId));

  // prune anything else that no longer matches current ids
  try { pruneClientLocalCache(mockClients.map(c => c.id)); } catch (_) {}

  showNotification('delete_success');
  persistClients();
  renderPage('clients');
}




async function updateHeaderDeviceInfo() {
  const elFw  = document.getElementById('di-fw');
  const elSn  = document.getElementById('di-sn');
  const elMac = document.getElementById('di-mac');
  if (!elFw || !elSn || !elMac) return;

  try {
    const r = await fetch('/api/status', { cache: 'no-store' });
    if (!r.ok) throw new Error('HTTP ' + r.status);
    const s = await r.json();

    const fw  = s.fw  || s.firmware || '--';
    const bld = s.bld || s.build    || '';
    const sn  = s.sn  || s.serial   || '--';
    const mac = s.mac || s.mac_sta  || '--';

    elFw.textContent  = bld ? `${fw} | ${bld}` : `${fw}`;
    elSn.textContent  = `${sn}`;
    elMac.textContent = `${mac}`;
  } catch (e) {
    // Transient network issues can happen; keep last known values.
  }
}

// --- EVENT LISTENERS ---
function setupEventListeners() {
  const contentArea = document.getElementById('content-area');

  document.querySelector('.sidebar-footer').addEventListener('click', (event) => {
    const langButton = event.target.closest('.lang-button');
    if (langButton && langButton.dataset.lang !== currentLang) changeLanguage(langButton.dataset.lang);
  });

  document.getElementById('main-nav').addEventListener('click', (event) => {
    event.preventDefault();
    const navLink = event.target.closest('a');
    if (navLink) {
      const pageId = navLink.id.substring('nav-'.length);
      renderPage(pageId, navLink);
    }
  });

  contentArea.addEventListener('click', (event) => {
    const target = event.target;

    // Kliensek lista: befejezett blokkok inline szerkesztése
    const doneDisplay = target && target.closest && target.closest('.done-display');
    if (doneDisplay) {
      const cid = doneDisplay.getAttribute('data-client-id');
      const wrap = doneDisplay.closest('.done-wrap');
      const input = wrap ? wrap.querySelector('.done-edit') : null;
      if (input) {
        doneDisplay.style.display = 'none';
        input.style.display = 'inline-block';
        input.value = (input.value || '0');
        setTimeout(()=>{ try{ input.focus(); input.select(); }catch(_){} }, 0);
      }
      return;
    }

    const stepperButton = target.closest('.stepper-btn');
    if (stepperButton) {
      const stepper = stepperButton.parentElement;
      const input = stepper.querySelector('input[type="number"]');
      if (!input) return;
      let currentValue = parseInt(input.value, 10);
      const step = parseInt(input.step, 10) || 5;
      const min = parseInt(input.min, 10);
      const max = parseInt(input.max, 10);
      if (stepperButton.classList.contains('stepper-up')) currentValue = Math.min(max, currentValue + step);
      else if (stepperButton.classList.contains('stepper-down')) currentValue = Math.max(min, currentValue - step);
      input.value = currentValue;
      input.dispatchEvent(new Event('input', { bubbles: true }));
      return;
    }

    const pageButton = target.closest('button[data-page-id]');
    if (pageButton) {
      const pageId = pageButton.dataset.pageId;
      if (pageId === 'datasheet_new') window.newClient = null;
      renderPage(pageId);
      return;
    }

    const accordionHeader = target.closest('.accordion-header');
    if (accordionHeader) {
      accordionHeader.nextElementSibling.classList.toggle('active');
      return;
    }

    const actionButton = target.closest('button[data-action]');
    if (actionButton) {
     const action = actionButton.dataset.action;
      const clientIdRaw = actionButton.dataset.clientId;
      // ID-ket mindenhol szövegként kezelünk (a firmware is stringet vár)
      const clientId = clientIdRaw;

      const actions = {
        'evaluate-audiogram': () => evaluateAudiogram(clientId),
        'generate-basic-plan': () => generateBasicPlan(clientId),
        'generate-recommended-plan': () => generateRecommendedPlan(clientId),
        'delete-client': () => deleteClient(clientId),
        'activate-client': () => activateClient(clientId),
        'start-calibration': () => startCalibration(),
        'record-calib-step': () => recordCalibStep(),
        'save-calibration': () => saveCalibration(),
        'refresh-log': () => fetchAndDisplayLog(),
        'download-log': () => downloadLog(),
        'clear-log': () => clearLog(),
        'sync-clients': () => synchronizeClients(),
        'sync-clear': () => clearDeviceClients(),
        'test-white-noise': () => startTestWhiteNoise(),
        'test-music': () => startTestMusic(),
        'test-stop': () => stopTestPlayback(),
        'refresh-clients': () => refreshClientsPage(),
      };
      if (actions[action]) actions[action]();
    }
  });

  contentArea.addEventListener('input', (event) => {
    setFormDirty();
    const target = event.target;

    // Kliensek lista: done-edit mezőben csak számok (mentés majd blur/Enter-re)
    if (target && target.classList && target.classList.contains('done-edit')) {
      // csak számjegyek
      const cleaned = String(target.value || '').replace(/[^0-9]/g,'').slice(0,2);
      target.value = cleaned;
      return;
    }

    if (target.id === 'diag-audiogram-checkbox') {
      const form = target.closest('form');
      const clientId = form.dataset.clientId;
      const client = (clientId === 'new') ? window.newClient : mockClients.find(c => c.id == clientId);
      if (client) {
        syncClientObjectWithForm(client);
        document.getElementById('audiogram-article').style.display = target.checked ? 'block' : 'none';
        document.getElementById('recommended-btn').style.display = target.checked ? 'inline-block' : 'none';
        if (target.checked) setTimeout(() => { drawAudiogram('l'); drawAudiogram('r'); }, 100);
      }
    } else if (target.name === 'client-dob') {
      calculateAndDisplayAge(target.value);
    } else if (target.closest('.audiogram-inputs-container')) {
      const input = target.closest('input[type="number"]');
      if (input) {
        const value = parseInt(input.value, 10);
        const step = parseInt(input.step, 10) || 5;
        if (!isNaN(value)) {
          const roundedValue = Math.round(value / step) * step;
          if (value !== roundedValue) input.value = roundedValue;
        }
        const side = input.dataset.side;
        if (side) drawAudiogram(side);
        const form = target.closest('form');
        const clientId = form.dataset.clientId;
        evaluateAudiogram(clientId);
      }
    } else if (target.id === 'test-volume') {
      const dB = parseInt(target.value, 10);
      if (!isNaN(dB)) {
        const valueSpan = document.getElementById('test-volume-value');
        if (valueSpan) valueSpan.textContent = dB;
        // FONTOS: a csúszka mozgatása önmagában ne állítsa át a készülék kimeneti
        // hangerőszintjét, ha csak "rákattintottunk" a Fejhallgató oldalra.
        // Csak akkor küldünk /api/output-ot, ha teszt lejátszás / kalibráció fut.
        if (g_allowLiveOutputVolume) {
          const percent = getPercentForDb(dB);
          if (!isNaN(percent)) setOutputVolume(percent);
        }
      }
    } else {
      const accordionItem = target.closest('.accordion-item');
      if (accordionItem) {
        if (target.closest('.volume-control')) {
          const parent = target.closest('.volume-control');
          const slider = parent.querySelector('input[type="range"]');
          const number = parent.querySelector('input[type="number"]');
          if (slider && number) { slider.value = target.value; number.value = target.value; }
        }
        updateAccordionHeader(accordionItem);
      }
    }
  });

  // Done mező mentése: blur/Enter (kattintásra szerkeszthető, nincs léptetés)
  function commitDoneEdit(input, cancel){
    if (!input) return;
    const cid = input.getAttribute('data-client-id');
    const wrap = input.closest('.done-wrap');
    const display = wrap ? wrap.querySelector('.done-display') : null;

    if (cancel){
      // vissza, mentés nélkül
      if (display){ display.style.display = 'inline-block'; }
      input.style.display = 'none';
      return;
    }

    let v = parseInt((input.value || '').replace(/[^0-9]/g,''), 10);
    if (!Number.isFinite(v)) v = 0;
    v = Math.max(0, Math.min(20, v));

    try { localStorage.setItem(`client_done_${cid}`, String(v)); } catch(_) {}

    // kijelzés: ha 0 és "soha nem volt még", akkor —/20 vagy 0/20 az aktív/ETA szerint
    let etaText = '—';
    try{
      const row = input.closest('tr');
      const etaCell = row ? row.querySelector('.col-eta') : null;
      if (etaCell) etaText = (etaCell.textContent || '').trim() || '—';
    }catch(_){}
    const isActive = (()=>{ try{ return window.__clientsLastStatus && String(window.__clientsLastStatus.active_client_id) === String(cid); }catch(_){ return false; }})();
    const hasStored = (()=>{ try{ return getDoneInfo(cid).has; }catch(_){ return true; }})();
    const doneText = (!hasStored && v===0 && etaText==='—' && !isActive) ? '—/20' : `${v}/20`;

    if (display){
      display.textContent = doneText;
      display.style.display = 'inline-block';
    }
    input.style.display = 'none';
  }

  contentArea.addEventListener('keydown', (event) => {
    const t = event.target;
    if (t && t.classList && t.classList.contains('done-edit')) {
      if (event.key === 'Enter') { event.preventDefault(); commitDoneEdit(t, false); }
      if (event.key === 'Escape') { event.preventDefault(); commitDoneEdit(t, true); }
    }
  });

  contentArea.addEventListener('focusout', (event) => {
    const t = event.target;
    if (t && t.classList && t.classList.contains('done-edit')) {
      commitDoneEdit(t, false);
    }
  }, true);

}

// --- MAIN APP INITIALIZATION ---
document.addEventListener('DOMContentLoaded', async () => {
  await initClients();
  populateLanguageSelector();
  setupEventListeners();
  renderPage('clients', document.getElementById('nav-clients'));
  startPresenceKeepalive();
  updateHeaderDeviceInfo();
  setInterval(updateHeaderDeviceInfo, 10000);
});

setInterval(() => {
  fetch('/api/presence/ping', { method: 'GET' }).catch(()=>{});
}, 5000);
window.addEventListener('beforeunload', () => {
  navigator.sendBeacon('/api/presence/leave'); // "lágy" release
});

// ================= MQTT (remote) ===========================
;(function(){
  const REMOTE_MQTT = {
    enabled: false, // KIKAPCSOLVA
    host: "1ff9493a12ff4399b4aff2d214da09ae.s1.eu.hivemq.cloud",
    port: 8884,
    wsPath: "/mqtt",
    username: "AITGO-0001",
    password: "2Berard#GO",
    base: "m5core2/aitgo",
    clientId: "trainer-" + Math.random().toString(16).slice(2)
  };

  let mqttClient = null;
  let mqttConnected = false;

  function loadScript(src, done){
    try{
      const s = document.createElement('script');
      s.src = src; s.async = true;
      s.onload = () => done && done();
      s.onerror = () => done && done(new Error('load fail'));
      document.head.appendChild(s);
    }catch(e){ done && done(e); }
  }

  function connectMQTT(){
    if (!window.mqtt || !REMOTE_MQTT.enabled) return;
    const url = `wss://${REMOTE_MQTT.host}:${REMOTE_MQTT.port}${REMOTE_MQTT.wsPath}`;
    mqttClient = window.mqtt.connect(url, {
      username: REMOTE_MQTT.username,
      password: REMOTE_MQTT.password,
      clientId: REMOTE_MQTT.clientId,
      keepalive: 30,
      reconnectPeriod: 3000,
      clean: true,
      protocolVersion: 4
    });

    mqttClient.on('connect', () => {
      mqttConnected = true;
      try{
        mqttClient.subscribe(`${REMOTE_MQTT.base}/status/#`);
        mqttClient.subscribe(`${REMOTE_MQTT.base}/ack/#`);
      }catch(_){}
      // trainer presence ping every 5s
      setInterval(() => {
        try{ mqttPublish('presence/ping', {ui:'web', ts: Date.now(), ip: location.host || ''}); }catch(_){}
      }, 5000);
      // request a snapshot on connect
      try{ mqttPublish('req/snapshot', {}); }catch(_){}
      console.log('[MQTT] connected');
    });

    mqttClient.on('close', () => { mqttConnected = false; console.log('[MQTT] closed'); });
    mqttClient.on('error', (e) => { console.warn('[MQTT] error', e && e.message); });

    mqttClient.on('message', (topic, payloadBuf) => {
      let payload = null;
      try { payload = JSON.parse(payloadBuf.toString()); } catch(_){}
      if (!payload) return;
      console.log('[MQTT] message', topic, payload);

      // Optional auto-apply if your app defines these functions:
      if (topic.endsWith('/status/snapshot') && typeof window.applyDeviceSnapshot === 'function'){
        window.applyDeviceSnapshot(payload);
      }
      if (topic.includes('/ack/') && typeof window.showAckToast === 'function'){
        window.showAckToast(topic.split('/ack/')[1], !!payload.ok, payload.message || '');
      }
    });
  }

  function mqttPublish(path, obj){
    if (!mqttClient || !mqttConnected) throw new Error('No MQTT connection');
    mqttClient.publish(`${REMOTE_MQTT.base}/${path}`, JSON.stringify(obj), { qos: 1, retain: false });
  }

  // Public helpers (you can call these from existing UI code)
  window.mqttAvailable     = () => mqttConnected;
  window.mqttPublish       = mqttPublish;
  window.mqttRequestSnapshot = () => { try{ mqttPublish('req/snapshot', {}); }catch(_){ } };
  window.mqttSendClients   = (clients) => { try{ mqttPublish('cmd/clients/set', {clients}); }catch(_){ } };
  window.mqttSendPlan      = (client_id, sessions) => { try{ mqttPublish('cmd/plan/set', {client_id, sessions}); }catch(_){ } };
  window.mqttOverrideLog   = (client_id, last_completed_block) => { try{ mqttPublish('cmd/log/override', {client_id, last_completed_block}); }catch(_){ } };

  // Boot
  document.addEventListener('DOMContentLoaded', () => {
    loadScript('https://unpkg.com/mqtt/dist/mqtt.min.js', (err) => {
      if (err) { console.warn('[MQTT] library load failed'); return; }
      connectMQTT();
    });
  });
})();
