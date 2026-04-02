// === HARDEN (non-invasive) ===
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
    "nav_calibration": "Kalibráció",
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
    "log_instructions": "Az eseménynapló az eszköz működése közbeni fontosabb eseményeket rögzíti, mint például a munkamenetek indítása vagy a Bluetooth kapcsolat állapota.",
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
    "log_title": "Eseménynapló",
    "log_refresh_btn": "Napló Frissítése",
    "log_download_btn": "Napló Letöltése (CSV)",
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

  "calibration_test_section_title": "Hangerő és tesztlejátszás",
  "calibration_target_volume_label": "Cél hangerő",
  "calibration_set_label": "Beállítva",
  "calibration_slider_hint": "A csúszkával a fejhallgató aktuális hangerőszintjét állítod.",

  "calibration_test_white_noise_btn": "Teszt fehérzaj",
  "calibration_test_music_btn": "Teszt zene",
  "calibration_test_stop_btn": "Leállítás",
  "calibration_profile_section_title": "Fejhallgató profil",
  "calibration_profile_active_label": "Aktív profil",
  "calibration_profile_none": "Nincs aktív profil",
  "calibration_profile_select_label": "Mentett profilok",
  "calibration_profile_select_btn": "Aktivál",
  "calibration_profile_create_title": "Új profil létrehozása",
  "calibration_profile_unit_id": "Egyedi azonosító",
  "calibration_profile_brand": "Márka",
  "calibration_profile_model": "Típus",
  "calibration_profile_notes": "Megjegyzés",
  "calibration_profile_create_btn": "Profil létrehozása",
  "calibration_profile_created": "Profil létrehozva és aktiválva!",
  "active_client_on_device": "Aktív kliens az eszközön",
"no_active_client": "Nincs aktív kliens",
  "client_status_active": "Aktív",
  "client_status_inactive": "Nincs aktiválva",
  "client_status_paused": "Szüneteltetve",
  "client_status_completed": "Befejezve",
  "client_progress_label": "Tréning állapot",
  "client_sessions_completed": "elvégzett alkalom",
  "client_total_sessions": "tervezett alkalom",
  "client_activate_btn": "Aktiválás",
  "client_deactivate_btn": "Leállítás",
  "client_switch_confirm": "Már van aktív kliens. Átvált erre a kliensre?",
  "client_activate_failed": "Az aktiválás nem sikerült.",
  "client_deactivate_failed": "A leállítás nem sikerült.",
  "client_completed_action": "Új ciklus később",
  "device_ready": "Rendben",
  "device_needs_attention": "Figyelem"
  },
  "en": {
    "language_name": "English",
    "language_label": "Language",
    "nav_clients": "Clients",
    "nav_calibration": "Calibration",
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
    "log_instructions": "The event log records important events during the device's operation, such as session starts or Bluetooth connection status.",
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
    "log_title": "Event Log",
    "log_refresh_btn": "Refresh Log",
    "log_download_btn": "Download Log (CSV)",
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

  "calibration_test_section_title": "Volume and Test Playback",
  "calibration_target_volume_label": "Target loudness",
  "calibration_set_label": "Set to",
  "calibration_slider_hint": "Use the slider to set the current headphone loudness.",

  "calibration_test_white_noise_btn": "Test white noise",
  "calibration_test_music_btn": "Test music",
  "calibration_test_stop_btn": "Stop",
  "calibration_profile_section_title": "Headphone Profile",
  "calibration_profile_active_label": "Active profile",
  "calibration_profile_none": "No active profile",
  "calibration_profile_select_label": "Saved profiles",
  "calibration_profile_select_btn": "Activate",
  "calibration_profile_create_title": "Create New Profile",
  "calibration_profile_unit_id": "Unique ID",
  "calibration_profile_brand": "Brand",
  "calibration_profile_model": "Model",
  "calibration_profile_notes": "Notes",
  "calibration_profile_create_btn": "Create Profile",
  "calibration_profile_created": "Profile created and activated!",
  "active_client_on_device": "Active client on device",
"no_active_client": "No active client",
  "client_status_active": "Active",
  "client_status_inactive": "Inactive",
  "client_status_paused": "Paused",
  "client_status_completed": "Completed",
  "client_progress_label": "Training status",
  "client_sessions_completed": "completed sessions",
  "client_total_sessions": "planned sessions",
  "client_activate_btn": "Activate",
  "client_deactivate_btn": "Stop",
  "client_switch_confirm": "Another client is already active. Switch to this client?",
  "client_activate_failed": "Activation failed.",
  "client_deactivate_failed": "Stop failed.",
  "client_completed_action": "New cycle later",
  "device_ready": "Ready",
  "device_needs_attention": "Attention"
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
    return parsed;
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

async function fetchClientsFromDevice() {
  try {
    const resp = await fetch('/api/clients', { cache: 'no-cache' });
    if (!resp.ok) return null;
    const data = await resp.json();
    if (!Array.isArray(data)) return null;
    return data;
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
// 2026-03-30: A gyakorlati mérések alapján kb. 30% alatt többnyire csak a háttérzaj
// mérhető megbízhatóan, ezért a kalibráció 10%-ról indul és 10%-os lépésekben halad
// 100%-ig. Ez egyszerűbb, gyorsabb és a trénerek számára jobban kezelhető mérési sor.
const CALIB_STEPS = [10,20,30,40,50,60,70,80,90,100];
let currentCalibStepIndex = 0;
let calibrationData = [];
let currentPage = 'clients';
const AUDIOGRAM_FREQUENCIES = [125,250,500,750,1000,1500,2000,3000,4000,6000,8000];
const AUDIOGRAM_DB_MIN = -10;
const AUDIOGRAM_DB_MAX = 120;

// Lejátszási állapotok (web-oldal szintjén)
let isTherapyPlaybackActive = false;  // valódi tréning blokk megy
let isTestPlaybackActive    = false;  // kalibrációs fehérzaj / teszt zene
let calibrationQuietModeActive = false;

function isHeadphonePlaybackActive() {
  return !!(isTherapyPlaybackActive || isTestPlaybackActive);
}

function beginCalibrationQuietMode() {
  calibrationQuietModeActive = true;
  stopPresenceKeepalive();
  if (typeof window.mqttPauseForPlayback === 'function') {
    try { window.mqttPauseForPlayback(); } catch (_) {}
  }
}

function endCalibrationQuietMode() {
  calibrationQuietModeActive = false;
  startPresenceKeepalive();
  if (typeof window.mqttResumeAfterPlayback === 'function') {
    try { window.mqttResumeAfterPlayback(); } catch (_) {}
  }
}

function isCalibrationNetworkQuiet() {
  return !!calibrationQuietModeActive;
}

// --- UTILITY / API FUNCTIONS ---
// MÓDOSÍTOTT: eszköz állapotának lekérése az /api/status-ról
// Eszköz állapotának lekérése az /api/status-ról
async function fetchDeviceStatus() {
  const r = await fetch('/api/status', { cache: 'no-store' });
  if (!r.ok) throw new Error('HTTP ' + r.status);
  const s = await r.json();

  lastDeviceContactTs = Date.now();
  setHeaderConnectionStatus('online', s.ap_ssid || '');

  const activeId =
    s.active_client_id ??
    s.activeClientId ??
    s.active_idx ??
    s.active_client ??
    s.activeClient ??
    null;

  let activeName =
    s.active_client_name ??
    s.activeClientName ??
    s.active_name ??
    s.client_name ??
    s.clientName ??
    null;

  if (!activeName && activeId !== null && Array.isArray(mockClients)) {
    const found = mockClients.find(c => String(c.id) === String(activeId));
    if (found && found.name) activeName = found.name;
  }

  return {
    hp_connected: !!(s.hp_connected ?? s.headphone_connected ?? s.hp_inserted ?? s.bt_connected),
    dev_batt: (typeof (s.dev_batt ?? s.device_battery) === 'number') ? (s.dev_batt ?? s.device_battery) : null,
    calib_ready: !!(s.calib_ready ?? s.calibration_ready ?? s.calib_wired),
    active_client_id: activeId,
    active_client_name: activeName || null,
  };
}



function normalizeSerialNumber(sn) {
  if (!sn) return null;
  if (sn.startsWith('AIT-GO-')) return sn;
  if (sn.startsWith('GO-')) return 'AIT-GO-' + sn.substring(3);
  return sn;
}

function formatTrainingMusicStatus(data) {
  if (!data) return { text: '—', color: '' };
  const status = data.music_status || '';
  if (status === 'no_sd') return { text: 'Nincs SD', color: '#f59e0b' };
  if (status === 'error') return { text: 'Olvasási hiba', color: '#ef4444' };
  if (status === 'empty') return { text: '0 fájl', color: '#ef4444' };
  if (typeof data.music_files === 'number') return { text: `${data.music_files} fájl`, color: data.music_files > 0 ? '#98f0a8' : '#ef4444' };
  return { text: '—', color: '' };
}

async function refreshSystemStatus() {
  try {
    const r = await fetch('/api/system/status', { cache: 'no-store' });
    if (!r.ok) throw new Error('HTTP ' + r.status);
    const data = await r.json();

    const setText = (id, value) => {
      const el = document.getElementById(id);
      if (el) el.textContent = value;
    };

    setText('fwVersion', data.firmware || '—');
    setText('deviceSn', normalizeSerialNumber(data.serial_number || data.sn || mockDeviceState.serial_number) || '—');

    let wifiLabel = '—';
    if (data.wifi) {
      if (data.wifi.mode === 'AP') wifiLabel = 'AP mód';
      else if (data.wifi.mode === 'STA' && data.wifi.connected) wifiLabel = 'Csatlakozva';
      else if (data.wifi.mode === 'STA') wifiLabel = 'Nincs kapcsolat';
      else if (data.wifi.mode === 'OFF') wifiLabel = 'Kikapcsolva';
    }
    setText('wifiMode', wifiLabel);
    setText('wifiIp', (data.wifi && data.wifi.ip) ? data.wifi.ip : '—');
    setText('hpStatus', data.headphone ? 'Csatlakoztatva' : 'Nincs');
    setText('battery', (typeof data.battery === 'number') ? `${data.battery}%` : '—');
    const musicInfo = formatTrainingMusicStatus(data);
    setText('musicCount', musicInfo.text);
    const musicEl = document.getElementById('musicCount');
    if (musicEl) musicEl.style.color = musicInfo.color || '';
    setText('calibStatus', data.calibration || 'Nincs');

    const healthEl = document.getElementById('deviceHealth');
    if (healthEl) {
      const needsAttention = !data.headphone || !data.battery || data.battery < 20 || !data.calibration || data.calibration === 'Nincs';
      healthEl.textContent = needsAttention ? getText('device_needs_attention') : getText('device_ready');
      healthEl.style.background = needsAttention ? 'rgba(253,224,71,0.92)' : 'rgba(134,217,147,0.92)';
      healthEl.style.color = needsAttention ? '#713f12' : '#14532d';
    }

    let otaLabel = 'Nincs ellenőrizve';
    if (data.ota) {
      if (data.ota.update_available && data.ota.available_version) otaLabel = `Elérhető: ${data.ota.available_version}`;
      else if (data.ota.state === 'up_to_date') otaLabel = 'Naprakész';
      else if (data.ota.state === 'checking') otaLabel = 'Ellenőrzés...';
    }
    setText('otaStatus', otaLabel);

    if (!(data.serial_number || data.sn || mockDeviceState.serial_number)) {
      fetchCalibrationStatusSnapshot().then(s => {
        const serial = normalizeSerialNumber(s.serial_number || s.sn) || '—';
        mockDeviceState.serial_number = serial;
        const el = document.getElementById('deviceSn');
        if (el) el.textContent = serial;
      }).catch(() => {});
    }

    if (data.active_client_id != null) {
      mockDeviceState.active_client_id = String(data.active_client_id);
      mockDeviceState.active_client_name = data.active_client_name || null;
    } else {
      mockDeviceState.active_client_id = null;
      mockDeviceState.active_client_name = null;
    }
  } catch (e) {
    console.warn('[SystemStatus] frissítés sikertelen', e);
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
  if (isCalibrationNetworkQuiet()) return;

  // ha van éppen kiválasztott kliens neve, ide behelyettesíthető:
  const currentClient = (window.newClient && window.newClient.name) ? window.newClient.name : "";
  presencePing({ client: currentClient });
  __presenceTimer = setInterval(() => {
    if (!isCalibrationNetworkQuiet()) presencePing({ client: currentClient });
  }, 10000);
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
  const navClients = document.querySelector('#nav-clients span');
  const navCalibration = document.querySelector('#nav-calibration span');
  const navLog = document.querySelector('#nav-log span');
  if (navClients) navClients.textContent = getText('nav_clients');
  if (navCalibration) navCalibration.textContent = getText('nav_calibration');
  if (navLog) navLog.textContent = getText('nav_log');
}
function changeLanguage(langCode) {
  currentLang = langCode;
  localStorage.setItem('language', langCode);
  document.documentElement.lang = langCode;
  populateLanguageSelector();
  renderPage(currentPage);
}

function setupCalibrationTestControls() {
  const slider = document.getElementById('test-volume');
  const number = document.getElementById('test-volume-number');

  if (!slider || !number) return;

  // induláskor a számmező vegye át a csúszka értékét
  number.value = slider.value;

  // csúszka mozgatásakor frissítjük a számmezőt
  slider.addEventListener('input', () => {
    number.value = slider.value;
  });

  // számmező módosításakor frissítjük a csúszkát
  number.addEventListener('change', () => {
    let v = parseInt(number.value, 10);
    if (isNaN(v)) return;

    const min = parseInt(slider.min, 10);
    const max = parseInt(slider.max, 10);

    if (v < min) v = min;
    if (v > max) v = max;

    slider.value = String(v);
    number.value = String(v);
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

function iconSvg(name) {
  const icons = {
    plus: `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 5v14"></path><path d="M5 12h14"></path></svg>`,
    edit: `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 20h9"></path><path d="M16.5 3.5a2.1 2.1 0 0 1 3 3L7 19l-4 1 1-4Z"></path></svg>`,
    play: `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="currentColor"><path d="M8 5.14v13.72a1 1 0 0 0 1.5.86l11-6.86a1 1 0 0 0 0-1.72l-11-6.86A1 1 0 0 0 8 5.14Z"></path></svg>`,
    stop: `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="currentColor"><rect x="6" y="6" width="12" height="12" rx="2"></rect></svg>`
  };
  return icons[name] || '';
}

function getClientProgressInfo(client) {
  const total = Array.isArray(client.trainings) && client.trainings.length ? client.trainings.length : 10;
  const completedRaw = Number(client.completed_blocks ?? client.completedBlocks ?? 0);
  const completed = Number.isFinite(completedRaw) ? Math.max(0, Math.min(total, completedRaw)) : 0;
  return { completed, total, percent: total > 0 ? Math.round((completed / total) * 100) : 0 };
}

function getClientStatusMeta(client, activeClientId) {
  const { completed, total } = getClientProgressInfo(client);
  const isActive = activeClientId !== null && String(client.id) === activeClientId;
  if (isActive) return { key: 'client_status_active', css: 'active', card: 'is-active' };
  if (completed >= total && total > 0) return { key: 'client_status_completed', css: 'completed', card: 'is-completed' };
  if (completed > 0) return { key: 'client_status_paused', css: 'paused', card: '' };
  return { key: 'client_status_inactive', css: '', card: '' };
}

function renderClientListPage(){
  const contentArea = document.getElementById('content-area');
  const activeClientId = (mockDeviceState && mockDeviceState.active_client_id != null)
    ? String(mockDeviceState.active_client_id)
    : null;

  const activeClient = activeClientId !== null
    ? mockClients.find(c => String(c.id) === activeClientId)
    : null;

  const bannerHtml = `
    <div class="active-client-banner">
      <div class="active-client-dot"></div>
      <div>
        <strong>${getText('active_client_on_device')}:</strong>
        <span>${activeClient ? activeClient.name : getText('no_active_client')}</span>
      </div>
    </div>`;

  const cards = mockClients.map(c => {
    const progress = getClientProgressInfo(c);
    const statusMeta = getClientStatusMeta(c, activeClientId);
    const dobText = c.dob || '—';
    const hasAudiogram = !!(c.diagnostics && (c.diagnostics.hasAudiogram || c.diagnostics.has_audiogram));
    return `
      <article class="client-card ${statusMeta.card}">
        <div class="client-card-header">
          <div>
            <h3 class="client-card-name">${c.name}</h3>
            <p class="client-card-subtitle">${getText('client_progress_label')}: ${progress.completed} / ${progress.total}</p>
          </div>
          <span class="client-status-badge ${statusMeta.css}">${getText(statusMeta.key)}</span>
        </div>

        <div class="client-progress-top">
          <strong>${progress.completed} / ${progress.total} ${getText('client_sessions_completed').toLowerCase()}</strong>
          <span>${progress.percent}%</span>
        </div>
        <div class="client-progress-track">
          <div class="client-progress-fill" style="width:${progress.percent}%"></div>
        </div>

        <div class="client-meta-grid">
          <div class="client-meta">
            <span>${getText('dob_label')}</span>
            <strong>${dobText}</strong>
          </div>
          <div class="client-meta">
            <span>Audiogram</span>
            <strong>${hasAudiogram ? 'Igen' : 'Nincs'}</strong>
          </div>
          <div class="client-meta">
            <span>${getText('client_sessions_completed')}</span>
            <strong>${progress.completed}</strong>
          </div>
          <div class="client-meta">
            <span>${getText('client_total_sessions')}</span>
            <strong>${progress.total}</strong>
          </div>
        </div>

        <div class="client-card-actions">
          <button class="btn btn-secondary btn-icon" data-page-id="datasheet_${c.id}">${iconSvg('edit')}<span>${getText('edit_btn')}</span></button>
          ${statusMeta.css === 'active'
            ? `<button class="btn btn-danger btn-icon" data-action="deactivate-client" data-client-id="${c.id}">${iconSvg('stop')}<span>${getText('client_deactivate_btn')}</span></button>`
            : `<button class="btn btn-primary btn-icon" data-action="activate-client" data-client-id="${c.id}">${iconSvg('play')}<span>${getText('client_activate_btn')}</span></button>`}
        </div>
      </article>`;
  }).join('');

  contentArea.innerHTML = `<article>
      <header>
        <h2>${getText('clients_title')}</h2>
        <p>${getText('clients_instructions')}</p>
      </header>
      ${bannerHtml}
      <div class="clients-toolbar">
        <button class="btn btn-primary btn-icon" data-page-id="datasheet_new">${iconSvg('plus')}<span>${getText('new_client_btn')}</span></button>
      </div>
      <section class="clients-grid">
        ${cards || `<article class="client-card"><p>${getText('no_data_available')}</p></article>`}
      </section>
    </article>`;
}

async function activateClientFromList(clientId) {
  const activeClient = mockClients.find(c => String(c.id) === String(clientId));
  if (!activeClient) {
    alert(getText('client_activate_failed'));
    return;
  }

  if (mockDeviceState.active_client_id != null && String(mockDeviceState.active_client_id) !== String(clientId)) {
    const ok = confirm(getText('client_switch_confirm'));
    if (!ok) return;
  }

  try {
    await fetch('/api/clients', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(mockClients),
    });
  } catch (e) {
    console.warn('POST /api/clients failed', e);
  }

  await loadCalibrationFromDevice();

  let blockNo = Math.max(1, Math.min((Number(activeClient.completed_blocks ?? 0) || 0) + 1, Array.isArray(activeClient.trainings) ? activeClient.trainings.length : 1));
  let percentForBlock = null;
  if (activeClient && Array.isArray(activeClient.trainings) && activeClient.trainings.length >= blockNo) {
    const sessionData = activeClient.trainings[blockNo - 1];
    const vl = Number(sessionData.vl);
    const vr = Number(sessionData.vr);
    let targetDb;
    if (activeClient.diagnostics && activeClient.diagnostics.stuttering) {
      targetDb = Number.isFinite(vr) ? vr : vl;
    } else if (Number.isFinite(vl) && Number.isFinite(vr)) {
      targetDb = (vl + vr) / 2.0;
    } else {
      targetDb = Number.isFinite(vl) ? vl : vr;
    }

    const p = getPercentForDb(targetDb);
    if (!isNaN(p)) {
      const pp = Math.round(p);
      if (pp >= 0 && pp <= 100) percentForBlock = pp;
    }
  }

  const body = { client_id: clientId, block: blockNo };
  if (percentForBlock !== null) body.percent = percentForBlock;

  try {
    const res = await fetch('/api/session/start', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
    if (!res.ok) throw new Error('HTTP ' + res.status);

    mockDeviceState.active_client_id = String(clientId);
    mockDeviceState.active_client_name = activeClient.name;
    isTherapyPlaybackActive = true;
    isTestPlaybackActive = false;
    showNotification('sync_success_notification');
    renderClientListPage();
    refreshSystemStatus();
  } catch (e) {
    console.warn('POST /api/session/start failed', e);
    alert(getText('client_activate_failed'));
  }
}

async function deactivateClientFromList(clientId) {
  try {
    const res = await fetch('/api/session/stop', { method: 'POST' });
    if (!res.ok) throw new Error('HTTP ' + res.status);
    mockDeviceState.active_client_id = null;
    mockDeviceState.active_client_name = null;
    isTherapyPlaybackActive = false;
    renderClientListPage();
    refreshSystemStatus();
  } catch (e) {
    console.warn('POST /api/session/stop failed', e);
    alert(getText('client_deactivate_failed'));
  }
}

// SZINKRON – módosítva: státusz lekérés + POST /api/clients
// SZINKRON – módosítva: státusz lekérés + POST /api/clients + állapot mentése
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
      <div class="grid">
        <button class="btn" data-action="refresh-log">${getText('log_refresh_btn')}</button>
        <button class="btn btn-secondary" data-action="download-log">${getText('log_download_btn')}</button>
        <button class="btn btn-danger" data-action="clear-log">${getText('log_clear_btn')}</button>
      </div>
      <div id="log-container" style="margin-top: 1rem;"></div>
    </article>`;
  fetchAndDisplayLog();
}

// NAPLÓ – módosítva: GET/DELETE /api/log
async function fetchAndDisplayLog() {
  const logContainer = document.getElementById('log-container');
  if (!logContainer) return;
  let csvData = '';
  try {
    const r = await fetch('/api/log', { cache: 'no-store' });
    csvData = await r.text();
  } catch(e) {
    console.warn('GET /api/log failed, fallback mock', e);
    csvData = mockLogData;
  }
  if (!csvData || csvData.trim() === '') {
    logContainer.innerHTML = `<p>A napló üres.</p>`;
    return;
  }
  const lines = csvData.trim().split('\n');
  const tableRows = lines.map(line => {
    const parts = line.split(';');
    const [timestamp, event, p1, p2, p3, p4] = parts;
    let details = '';
    switch(event) {
      case 'SESSION_START':
        details = `Kliens: ${p1}, Alk.: ${p2}, M5 Akku: ${p3}%, Fejhallgató Akku: ${p4}%`;
        break;
      case 'SESSION_END':
        details = `Állapot: ${p1}`;
        break;
      case 'BT_CONNECTED':
      case 'BT_DISCONNECTED':
        details = `Eszköz: ${p1}`;
        break;
      default:
        details = [p1, p2, p3, p4].filter(Boolean).join(', ');
    }
    return `<tr><td>${timestamp}</td><td>${event}</td><td>${details}</td></tr>`;
  }).join('');
  logContainer.innerHTML = `
    <table role="grid">
      <thead>
        <tr>
          <th>${getText('log_table_header_time')}</th>
          <th>${getText('log_table_header_event')}</th>
          <th>${getText('log_table_header_details')}</th>
        </tr>
      </thead>
      <tbody>${tableRows}</tbody>
    </table>`;
}

async function downloadLog() {
  try {
    const r = await fetch('/api/log', { cache: 'no-store' });
    const csv = await r.text();
    const blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
    const link = document.createElement("a");
    const url = URL.createObjectURL(blob);
    link.href = url;
    link.download = "ait-go-log.csv";
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);
  } catch(e) {
    alert('Letöltési hiba');
  }
}

async function clearLog() {
  if (!confirm(getText('log_clear_confirm'))) return;
  try { await fetch('/api/log', { method: 'DELETE' }); }
  catch(e) { console.warn('DELETE /api/log failed', e); }
  showNotification('log_cleared_notification');
  fetchAndDisplayLog();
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

  // Biztosan létező végpont: /api/output
  // A firmware-ben ez audio_set_volume_percent()-et hív.
  fetch('/api/output', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ percent })
  }).catch(e => console.warn('POST /api/output failed', e));
}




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
function startTestWhiteNoise() {
  isTherapyPlaybackActive = false;
  isTestPlaybackActive = true;
  beginCalibrationQuietMode();

  const slider = document.getElementById('test-volume');
  let dB = slider ? parseInt(slider.value, 10) : 55;
  if (isNaN(dB)) dB = 55;

  const percent = getPercentForDb(dB);
  setOutputVolume(percent);

  fetch('/api/play?path=/pinknoise/band_limited_pink_noise_125_8000Hz_5min_matched.wav')
    .catch(e => console.warn('GET /api/play (white noise) failed', e));
}

// Teszt zene – az első zene a /musics könyvtárból
function startTestMusic() {
  isTherapyPlaybackActive = false;
  isTestPlaybackActive = true;
  beginCalibrationQuietMode();

  const slider = document.getElementById('test-volume');
  let dB = slider ? parseInt(slider.value, 10) : 55;
  if (isNaN(dB)) dB = 55;

  const percent = getPercentForDb(dB);
  setOutputVolume(percent);

  // ha a firmware úgy van megírva, hogy path nélkül az első zenét játssza:
  fetch('/api/play')
    .catch(e => console.warn('GET /api/play (music) failed', e));
}

// Lejátszás leállítása (fehérzaj + zene)
function stopTestPlayback() {
  isTestPlaybackActive = false;
  isTherapyPlaybackActive = false;
  endCalibrationQuietMode();

  fetch('/api/stop')
    .catch(e => console.warn('GET /api/stop failed', e));

  if (currentPage === 'calibration') {
    setTimeout(() => { refreshCalibrationSectionI(); }, 150);
  }
}




async function loadCalibrationProfiles() {
  try {
    const res = await fetch('/api/calibration/profiles', { cache: 'no-store' });
    if (!res.ok) return { ok: false, active_unit_id: '', profiles: [] };
    return await res.json();
  } catch (e) {
    console.warn('[CALIB] profile list failed', e);
    return { ok: false, active_unit_id: '', profiles: [] };
  }
}

async function loadActiveCalibrationProfile() {
  try {
    const res = await fetch('/api/calibration/profile/active', { cache: 'no-store' });
    if (!res.ok) return null;
    return await res.json();
  } catch (e) {
    console.warn('[CALIB] active profile failed', e);
    return null;
  }
}

async function createCalibrationProfile() {
  const unit_id = (document.getElementById('calib-profile-unit-id')?.value || '').trim();
  const brand   = (document.getElementById('calib-profile-brand')?.value || '').trim();
  const notes   = (document.getElementById('calib-profile-notes')?.value || '').trim();
  if (!unit_id) { alert(getText('calibration_profile_unit_id') + ' kötelező.'); return; }
  const res = await fetch('/api/calibration/profile', {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ unit_id, brand, model: '', notes })
  });
  if (!res.ok) { let msg='Profile create failed'; try { msg=(await res.json()).error || msg; } catch(_){} alert(msg); return; }
  showNotification('calibration_profile_created');
  await refreshCalibrationProfileUi();
  await refreshMeasurementProfileLabel();
  toggleNewProfileForm(false);
  ['calib-profile-unit-id','calib-profile-brand','calib-profile-notes'].forEach(id => { const el=document.getElementById(id); if (el) el.value=''; });
}

async function selectCalibrationProfile() {
  const unit_id = document.getElementById('calib-profile-select')?.value || '';
  if (!unit_id) return;
  const res = await fetch('/api/calibration/profile/select', {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ unit_id })
  });
  if (!res.ok) { let msg='Profile select failed'; try { msg=(await res.json()).error || msg; } catch(_){} alert(msg); return; }
  await refreshCalibrationProfileUi();
  await loadCalibrationFromDevice();
  await refreshMeasurementProfileLabel();
  calibrationStarted = false;
  await updateCalibrationStartButtonState();
}

async function refreshCalibrationProfileUi() {
  const listData = await loadCalibrationProfiles();
  const activeData = await loadActiveCalibrationProfile();
  const activeLabel = document.getElementById('calib-active-profile');
  const selectEl = document.getElementById('calib-profile-select');
  if (activeLabel) activeLabel.textContent = getProfileLabel(activeData);
  if (selectEl) {
    selectEl.innerHTML = '';
    const items = Array.isArray(listData.profiles) ? listData.profiles : [];
    if (!items.length) {
      const opt = document.createElement('option');
      opt.value = '';
      opt.textContent = getText('calibration_profile_none');
      selectEl.appendChild(opt);
    } else {
      items.forEach(p => {
        const opt = document.createElement('option');
        opt.value = p.unit_id;
        opt.textContent = getProfileLabel(p);
        if (p.unit_id === listData.active_unit_id) opt.selected = true;
        selectEl.appendChild(opt);
      });
    }
  }
}

const CALIB_UI_FW_FALLBACK = "v0.1.01";
let calibrationStarted = false;

let lastDeviceContactTs = 0;


function clearCalibrationSectionI() {
  const ids = ['calib-fw-version','calib-sn','calib-mac-address'];
  ids.forEach(id => {
    const el = document.getElementById(id);
    if (el) el.textContent = '—';
  });

  const hpEl = document.getElementById('calib-hp-state');
  const battEl = document.getElementById('calib-device-batt');
  const calEl = document.getElementById('calib-calib-state');

  if (hpEl) {
    hpEl.textContent = 'Nincs kapcsolat';
    hpEl.className = 'status-realtime-value warn';
  }
  if (battEl) {
    battEl.textContent = '—';
    battEl.className = 'status-realtime-value warn';
  }
  if (calEl) {
    calEl.textContent = 'Nincs kapcsolat';
    calEl.className = 'status-realtime-value warn';
  }
}
function setHeaderConnectionStatus(state, label = '') {
  const el = document.getElementById('header-connection-status');
  if (!el) return;

  el.className = `connection-badge ${state}`;
  if (state === 'online') {
    el.textContent = label ? `ONLINE · ${label}` : 'ONLINE';
  } else if (state === 'offline') {
    el.textContent = 'OFFLINE';
  } else {
    el.textContent = 'KAPCSOLAT…';
  }
}


async function fetchCalibrationStatusSnapshot() {
  const r = await fetch('/api/status', { cache: 'no-store' });
  if (!r.ok) throw new Error('HTTP ' + r.status);
  const s = await r.json();

  lastDeviceContactTs = Date.now();
  setHeaderConnectionStatus('online', s.ap_ssid || '');
  if (s.serial_number || s.sn) mockDeviceState.serial_number = normalizeSerialNumber(s.serial_number || s.sn);

  return s;
}

async function fetchDeviceIdentity() {
  const s = await fetchCalibrationStatusSnapshot();
  return {
    ap_ssid: s.ap_ssid || null,
    fw_version: s.fw_version || null,
    build_date: s.build_date || s.build || s.fw_date || null,
    serial_number: normalizeSerialNumber(s.serial_number || s.sn) || null,
    mac: s.mac || null,
  };
}

async function refreshCalibrationSectionI(snapshot = null) {
  try {
    const s = snapshot || await fetchCalibrationStatusSnapshot();

    const id = {
      ap_ssid: s.ap_ssid || null,
      fw_version: s.fw_version || null,
      build_date: s.build_date || s.build || s.fw_date || null,
      serial_number: normalizeSerialNumber(s.serial_number || s.sn) || null,
      mac: s.mac || null,
    };

    const st = {
      hp_connected: !!(s.hp_connected ?? s.hp_inserted),
      dev_batt: (typeof s.dev_batt === 'number') ? s.dev_batt : null,
      calib_ready: !!s.calib_ready,
    };

    const fwEl = document.getElementById('calib-fw-version');
    const snEl = document.getElementById('calib-sn');
    const macEl = document.getElementById('calib-mac-address');
    const hpEl = document.getElementById('calib-hp-state');
    const battEl = document.getElementById('calib-device-batt');
    const calEl = document.getElementById('calib-calib-state');

    if (fwEl) fwEl.textContent = id.build_date ? `${id.fw_version} | ${id.build_date}` : (id.fw_version || '—');
    if (snEl) snEl.textContent = id.serial_number || '—';
    if (macEl) macEl.textContent = id.mac || '—';

    if (hpEl) {
      hpEl.textContent = st.hp_connected ? getText('modal_bt_connected') : getText('modal_bt_disconnected');
      hpEl.className = st.hp_connected ? 'status-realtime-value ok' : 'status-realtime-value warn';
    }
    if (battEl) {
      battEl.textContent = st.dev_batt !== null ? `${st.dev_batt}%` : getText('modal_battery_unknown');
      battEl.className = (st.dev_batt !== null && st.dev_batt < 20) ? 'status-realtime-value warn' : 'status-realtime-value ok';
    }
    if (calEl) {
      calEl.textContent = st.calib_ready ? getText('modal_calibration_ready') : getText('modal_calibration_missing');
      calEl.className = st.calib_ready ? 'status-realtime-value ok' : 'status-realtime-value warn';
    }
  } catch (e) {
    setHeaderConnectionStatus('offline');
    clearCalibrationSectionI();
  }
}

function getProfileLabel(profile) {
  if (!profile) return getText('calibration_profile_none');
  const brand = profile.brand || '';
  const model = profile.model || '';
  const unit = profile.unit_id || '';
  const left = `${brand}${model ? ' ' + model : ''}`.trim();
  if (left && unit) return `${left} (${unit})`;
  return left || unit || getText('calibration_profile_none');
}

function toggleNewProfileForm(show) { const box = document.getElementById('new-profile-box'); if (box) box.classList.toggle('hidden', !show); }

function getCalibrationStatsHtml() {
  if (!Array.isArray(calibrationData) || calibrationData.length === 0) return `<div class="measure-kpi-grid compact"><div class="measure-kpi-box"><span>Mérési pontok</span><strong>0</strong></div><div class="measure-kpi-box"><span>Min / Max</span><strong>-</strong></div><div class="measure-kpi-box"><span>Tartomány</span><strong>-</strong></div></div>`;
  const values = calibrationData.map(p => Number(p.db)).filter(v => !isNaN(v));
  if (!values.length) return `<div class="measure-kpi-grid compact"><div class="measure-kpi-box"><span>Mérési pontok</span><strong>0</strong></div><div class="measure-kpi-box"><span>Min / Max</span><strong>-</strong></div><div class="measure-kpi-box"><span>Tartomány</span><strong>-</strong></div></div>`;
  const min = Math.min(...values), max = Math.max(...values);
  return `<div class="measure-kpi-grid compact"><div class="measure-kpi-box"><span>Mérési pontok</span><strong>${values.length}</strong></div><div class="measure-kpi-box"><span>Min / Max</span><strong>${min.toFixed(1)} / ${max.toFixed(1)} dB</strong></div><div class="measure-kpi-box"><span>Tartomány</span><strong>${(max-min).toFixed(1)} dB</strong></div></div>`;
}

async function refreshMeasurementProfileLabel() {
  const activeData = await loadActiveCalibrationProfile();
  const label = getProfileLabel(activeData);
  ['measure-active-profile','profile-active-line','calib-active-profile'].forEach(id => {
    const el = document.getElementById(id);
    if (el) el.textContent = label;
  });
}

async function updateCalibrationStartButtonState() {
  const btn = document.getElementById('start-calibration-btn');
  if (!btn) return;

  let hasActiveProfile = false;
  try {
    const activeData = await loadActiveCalibrationProfile();
    hasActiveProfile = !!(activeData && activeData.unit_id);
  } catch (_) {
    hasActiveProfile = false;
  }

  if (!hasActiveProfile) {
    btn.disabled = true;
    btn.classList.add('is-disabled');
    btn.textContent = getText('calib_start_btn');
    return;
  }

  if (calibrationStarted) {
    btn.disabled = true;
    btn.classList.add('is-disabled');
    btn.textContent = 'Mérés folyamatban…';
  } else {
    btn.disabled = false;
    btn.classList.remove('is-disabled');
    btn.textContent = getText('calib_start_btn');
  }
}

function updateCalibrationProgress() {
  const fillEl = document.getElementById('measure-progress-fill');
  const textEl = document.getElementById('measure-progress-text');
  if (!fillEl || !textEl) return;

  const total = CALIB_STEPS.length;
  const done = Math.min(calibrationData.length, total);
  const percent = total > 0 ? (done / total) * 100 : 0;

  fillEl.style.width = `${percent}%`;
  textEl.textContent = `${done} / ${total}`;
}

function updateMeasureCurrentPercentLabel() {
  const el = document.getElementById('measure-current-percent');
  if (!el) return;
  if (currentCalibStepIndex < CALIB_STEPS.length) {
    el.textContent = `${CALIB_STEPS[currentCalibStepIndex]}%`;
  } else if (calibrationData.length) {
    const last = calibrationData[calibrationData.length - 1];
    el.textContent = last ? `${last.percent}%` : '—';
  } else {
    el.textContent = '—';
  }
}

function focusMeasurementInput(clearValue = false) {
  const input = document.getElementById('db-input');
  if (!input) return;
  if (clearValue) input.value = '';
  input.focus();
  input.select();
}

// Kalibrációs oldal fő render
function renderCalibrationPage() {
  const contentArea = document.getElementById('content-area');
  const t = getText;

  contentArea.innerHTML = `
    <div class="page calibration-page">
      <header class="page-header">
        <h2>${t('calib_title')}</h2>
        <p>${t('calib_instructions')}</p>
      </header>

      <section class="ui-section calibration-section">
        <div class="section-title">II. Fejhallgató kiválasztás</div>
        <div class="section-body">
          <div class="profile-active-row">
            <span>Aktív profil</span>
            <strong id="calib-active-profile">${t('calibration_profile_none')}</strong>
          </div>

          <div class="profile-select-row v2">
            <label class="profile-select-wrap">
              <span>Mentett profilok</span>
              <select id="calib-profile-select"></select>
            </label>
            <button class="btn btn-secondary" data-action="select-calibration-profile">Kiválasztás</button>
            <button class="btn" type="button" onclick="toggleNewProfileForm(true)">Új profil</button>
          </div>

          <div id="new-profile-box" class="new-profile-box hidden">
            <div class="profile-create-grid single-row">
              <label>Egyedi azonosító
                <input id="calib-profile-unit-id" type="text" placeholder="pl. AKG-K92-01">
              </label>
              <label>Márka
                <input id="calib-profile-brand" type="text" placeholder="AKG">
              </label>
              <label>Megjegyzés
                <input id="calib-profile-notes" type="text">
              </label>
            </div>
            <div class="profile-create-actions">
              <button class="btn" data-action="create-calibration-profile">Profil mentés</button>
            </div>
          </div>
        </div>
      </section>

      <section class="ui-section calibration-section">
        <div class="section-title">III. Mérés</div>
        <div class="section-body">

          <div class="measure-start-row">
            <button class="btn" id="start-calibration-btn" data-action="start-calibration">${t('calib_start_btn')}</button>
          </div>

          <div class="measure-compact-row measure-compact-row--v2">
            <div class="measure-inline-box current-percent">
              <span>Hangerő</span>
              <strong id="measure-current-percent">—</strong>
            </div>

            <div class="measure-inline-field narrow">
              <label for="db-input">Mért érték (dBA)</label>
              <input type="number" id="db-input" name="db-input" placeholder="pl. 75" inputmode="numeric">
            </div>

            <div class="measure-inline-action measure-inline-action--compact">
              <button class="btn btn-secondary" id="record-calib-btn" data-action="record-calib-step">${t('calib_record_btn')}</button>
            </div>
          </div>

          <div class="measure-progress-wrap">
            <div class="measure-progress-meta">
              <span>Haladás</span>
              <strong id="measure-progress-text">0 / ${CALIB_STEPS.length}</strong>
            </div>
            <div class="measure-progress-bar">
              <div id="measure-progress-fill" class="measure-progress-fill" style="width:0%"></div>
            </div>
          </div>

          <div id="calib-workspace" class="calib-workspace"></div>
        </div>
      </section>

      <section class="ui-section calibration-section">
        <div class="section-title">IV. Hangerő ellenőrzés</div>
        <div class="section-body">
          <div class="calibration-test-bar">
            <div class="form-row calib-slider-wrap">
              <label for="test-volume">${t('calibration_target_volume_label')}</label>
              <div class="slider-row">
                <input type="range" id="test-volume" min="40" max="85" value="55">
                <input type="number" id="test-volume-number" min="40" max="85" value="55" class="calib-number-input">
                <span class="unit">dB</span>
              </div>
              <p class="helper-text">${t('calibration_slider_hint')}</p>
            </div>

            <div class="button-row calib-test-buttons">
              <button class="btn" data-action="test-white-noise">Teszt hang</button>
              <button class="btn" data-action="test-music">${t('calibration_test_music_btn')}</button>
              <button class="btn btn-secondary" data-action="test-stop">${t('calibration_test_stop_btn')}</button>
            </div>
          </div>
        </div>
      </section>

      <div id="calib_success_notification" class="toast hidden">
        <span>${t('calib_success_notification')}</span>
      </div>
    </div>
  `;

  renderCalibWorkspace();
  setupCalibrationTestControls();
  loadCalibrationFromDevice();
  refreshCalibrationProfileUi();
  refreshMeasurementProfileLabel();
  refreshCalibrationSectionI();
  updateCalibrationStartButtonState();
  updateMeasureCurrentPercentLabel();
  updateCalibrationProgress();
  setTimeout(() => focusMeasurementInput(false), 50);
  setHeaderConnectionStatus('checking');
}

// Kalibráció indítása – fehérzaj elindítása + első lépés kirajzolása
function startCalibration() {
  currentCalibStepIndex = 0;
  calibrationData = [];
  calibrationStarted = true;
  isTherapyPlaybackActive = false;
  isTestPlaybackActive = true;
  beginCalibrationQuietMode();
  const firstPercent = CALIB_STEPS[0];
  setOutputVolume(firstPercent);
  fetch('/api/play?path=/pinknoise/band_limited_pink_noise_125_8000Hz_5min_matched.wav').catch(e => console.warn('GET /api/play (white noise, calib) failed', e));
  renderCalibWorkspace();
  focusMeasurementInput(true);
}

// Egy lépés rögzítése (aktuális % + mért dB)
function recordCalibStep() {
  const measuredDbInput = document.getElementById('db-input');
  const measuredDb = parseFloat(measuredDbInput.value);
  if (isNaN(measuredDb)) { alert('Kérlek, adj meg egy érvényes számot!'); focusMeasurementInput(false); return; }
  const percent = CALIB_STEPS[currentCalibStepIndex];
  const existingIdx = calibrationData.findIndex(d => d.percent === percent);
  if (existingIdx >= 0) calibrationData[existingIdx].db = measuredDb; else calibrationData.push({ percent, db: measuredDb });
  if (currentCalibStepIndex < CALIB_STEPS.length - 1) { currentCalibStepIndex++; const nextPercent = CALIB_STEPS[currentCalibStepIndex]; setOutputVolume(nextPercent); }
  else {
    fetch('/api/stop').catch(e => console.warn('GET /api/stop (calib end) failed', e));
    isTestPlaybackActive = false;
    currentCalibStepIndex = CALIB_STEPS.length;
  }
  renderCalibWorkspace();
  focusMeasurementInput(true);
}

// Kalibrációs adatok mentése a firmware felé
async function saveCalibration() {
  const backupData = Array.isArray(calibrationData)
    ? calibrationData.map(p => ({
        percent: Number(p.percent),
        db: Number(p.db)
      }))
    : [];

  try {
    const response = await fetch('/api/calibration', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(calibrationData)
    });

    if (!response.ok) throw new Error('HTTP ' + response.status);

    showNotification('calib_success_notification');

    calibrationStarted = false;

    const saveBtn = document.getElementById('save-calibration-btn');
    if (saveBtn) {
      saveBtn.disabled = true;
      saveBtn.classList.add('is-saved');
      saveBtn.textContent = 'Elmentve ✓';
    }

    // Megpróbáljuk visszatölteni az aktív fejhallgatóhoz tartozó mentett görbét.
    await loadCalibrationFromDevice(true);

    // Ha az eszköz még üreset adott vissza, akkor a helyi mérés maradjon képen.
    if (!Array.isArray(calibrationData) || calibrationData.length === 0) {
      calibrationData = backupData;
      currentCalibStepIndex = CALIB_STEPS.length;
      calibrationStarted = false;
      renderCalibWorkspace();
    }

    endCalibrationQuietMode();
    await refreshCalibrationSectionI();
    await refreshMeasurementProfileLabel();
    await updateCalibrationStartButtonState();

  } catch (e) {
    console.error('Hiba a kalibráció mentésekor:', e);
    alert('Hiba a kalibráció mentésekor.');
  }
}

// Elmentett kalibrációs görbe betöltése az eszközről
async function loadCalibrationFromDevice(preserveOnEmpty = false) {
  try {
    const res = await fetch('/api/calibration', { cache: 'no-store' });
    if (!res.ok) {
      console.warn('GET /api/calibration failed', res.status);
      return;
    }

    const data = await res.json();

    if (!Array.isArray(data) || data.length === 0) {
      if (!preserveOnEmpty) {
        calibrationData = [];
        currentCalibStepIndex = 0;
        calibrationStarted = false;
        renderCalibWorkspace();
      }
      return;
    }

    calibrationData = data
      .map(p => ({
        percent: Number(p.percent),
        db: Number(p.db)
      }))
      .filter(p => !isNaN(p.percent) && !isNaN(p.db))
      .sort((a, b) => a.percent - b.percent);

    currentCalibStepIndex = CALIB_STEPS.length;
    calibrationStarted = false;
    renderCalibWorkspace();

  } catch (err) {
    console.warn('Error loading calibration from device:', err);
  }
}

// Kalibrációs munkaterület (aktuális lépés + táblázat + grafikon)
function renderCalibWorkspace() {
  const workspace = document.getElementById('calib-workspace');
  if (!workspace) return;
  updateCalibrationStartButtonState();
  updateMeasureCurrentPercentLabel();
  updateCalibrationProgress();

  const tableRows = calibrationData.map(data => `<tr><td>${data.percent}%</td><td>${Number(data.db).toFixed(1)} dB</td></tr>`).join('');
  workspace.innerHTML = `
    <div class="measure-results-grid">
      <div class="measure-results-card">
        <div class="measure-results-header"><h4>Beállított / mért hangerő</h4><span id="profile-active-line"></span></div>
        <div class="measure-table-wrap"><table role="grid" class="calib-results"><thead><tr><th>${getText('calib_table_header_percent')}</th><th>${getText('calib_table_header_db')}</th></tr></thead><tbody>${tableRows}</tbody></table></div>
      </div>
      <div class="measure-results-card">
        <div class="measure-results-header"><h4>Kalibrációs görbe</h4><span>Élő előnézet</span></div>
        <canvas id="calib-graph" width="560" height="320" class="calib-graph-canvas"></canvas>
      </div>
    </div>
    <div class="measure-save-row"><button class="btn" id="save-calibration-btn" data-action="save-calibration" ${currentCalibStepIndex < CALIB_STEPS.length ? 'disabled' : ''}>${getText('calib_finish_btn')}</button></div>`;

  if (calibrationData.length > 0) drawCalibrationGraph(calibrationData);
  refreshMeasurementProfileLabel();
}

// Egyszerű %-dB grafikon kirajzolása canvasra
function drawCalibrationGraph(data) {
  const canvas = document.getElementById('calib-graph');
  if (!canvas || !canvas.getContext) return;
  const ctx = canvas.getContext('2d'); const w=canvas.width, h=canvas.height; ctx.clearRect(0,0,w,h); if(!data||!data.length) return;
  const paddingLeft=52,paddingRight=14,paddingTop=18,paddingBottom=42; const ys=data.map(d=>d.db), minX=0,maxX=100;
  let minY=Math.min.apply(null,ys), maxY=Math.max.apply(null,ys); const marginY=2; minY=Math.floor(minY-marginY); maxY=Math.ceil(maxY+marginY);
  const plotW=w-paddingLeft-paddingRight, plotH=h-paddingTop-paddingBottom; const xToPx=x=>paddingLeft+((x-minX)/(maxX-minX))*plotW; const yToPx=y=>paddingTop+plotH-((y-minY)/(maxY-minY))*plotH;
  ctx.strokeStyle='#cfd6df'; ctx.lineWidth=1; ctx.beginPath(); ctx.moveTo(paddingLeft,paddingTop); ctx.lineTo(paddingLeft,paddingTop+plotH); ctx.lineTo(paddingLeft+plotW,paddingTop+plotH); ctx.stroke();
  ctx.fillStyle='#5b6475'; ctx.font='12px sans-serif'; ctx.textAlign='right';
  const ySteps=Math.max(4,Math.min(8,Math.round((maxY-minY)/5))), yStepVal=(maxY-minY)/ySteps;
  for(let i=0;i<=ySteps;i++){ const yVal=minY+i*yStepVal, yPx=yToPx(yVal); ctx.fillText(yVal.toFixed(0),paddingLeft-8,yPx+4); ctx.strokeStyle='#edf0f4'; ctx.beginPath(); ctx.moveTo(paddingLeft,yPx); ctx.lineTo(paddingLeft+plotW,yPx); ctx.stroke(); }
  const xTicks=[5,10,15,20,30,40,50,60,70,80,90,100]; ctx.textAlign='center';
  for (const t of xTicks) { const xPx=xToPx(t); ctx.fillStyle='#5b6475'; ctx.fillText(String(t),xPx,paddingTop+plotH+18); ctx.strokeStyle='#f5f6f8'; ctx.beginPath(); ctx.moveTo(xPx,paddingTop); ctx.lineTo(xPx,paddingTop+plotH); ctx.stroke(); }
  const sorted=data.slice().sort((a,b)=>a.percent-b.percent); ctx.strokeStyle='#c92a2a'; ctx.lineWidth=2; ctx.beginPath(); sorted.forEach((d,idx)=>{ const x=xToPx(d.percent), y=yToPx(d.db); if(idx===0) ctx.moveTo(x,y); else ctx.lineTo(x,y); }); ctx.stroke();
  ctx.fillStyle='#c92a2a'; sorted.forEach(d=>{ const x=xToPx(d.percent), y=yToPx(d.db); ctx.beginPath(); ctx.arc(x,y,3,0,Math.PI*2); ctx.fill(); });
  ctx.save(); ctx.fillStyle='#5b6475'; ctx.font='12px sans-serif'; ctx.textAlign='center'; ctx.fillText('Hangerő (%)', paddingLeft+plotW/2, h-8); ctx.translate(14,paddingTop+plotH/2); ctx.rotate(-Math.PI/2); ctx.fillText('Mért hangszint (dB)',0,0); ctx.restore();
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
  const filters = [1000,1500,2000,3000,4000,8000];
  const planItemsHTML = client.trainings.map((sessionData, i) => {
    const volumeSummary = `<span style="color:var(--audiogram-right-color)">R:${sessionData.vr}dB</span> / <span style="color:var(--audiogram-left-color)">L:${sessionData.vl}dB</span>`;
    const activeFilters = filters.map((hz, idx) => sessionData.f[idx] ? (hz < 1000 ? hz : `${hz/1000}k`) : null).filter(Boolean).join(', ');
    const filterSummary = activeFilters ? `| ${getText('filters')}: ${activeFilters}` : '';
    const filterHTML = filters.map((hz, idx) => `<label><input type="checkbox" ${sessionData.f[idx] ? 'checked':''} data-session-index="${i}" data-filter-index="${idx}"> ${hz} Hz</label>`).join('');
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
    if (!window.newClient) window.newClient = { id:'new', name:'', dob:'', diagnostics:{ hasAudiogram:true }, audiogram:{ l: Array(11).fill(0), r: Array(11).fill(0) }, trainings: Array.from({length:20}, () => ({vl:65, vr:65, f:Array(6).fill(false)})) };
    client = window.newClient;
  } else {
    client = mockClients.find(c => c.id == clientId);
  }
  if (!client) { renderPage('clients'); return; }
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
  client.trainings.forEach(session => { session.f = filtersToSet.slice(); });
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
    filterCheckboxes.forEach((cb, idx) => {
      clientToSave.trainings[i].f[idx] = cb.checked;
    });
  }

  showNotification('save_success');

  if (isNewClient) {
    clientToSave.id = mockClients.length > 0
      ? Math.max(...mockClients.map(c => c.id)) + 1
      : 0;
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

  // Összehasonlítás szövegesen, hogy a "1" és 1, illetve "P1" típusú ID-k is működjenek
  mockClients = mockClients.filter(c => String(c.id) !== String(clientId));

  showNotification('delete_success');
  persistClients();
  renderPage('clients');
}

async function updateClock() {
  try {
    if (isCalibrationNetworkQuiet()) {
      return;
    }

    if (currentPage === 'calibration') {
      await refreshCalibrationSectionI();
      return;
    }

    const r = await fetch('/api/status', { cache: 'no-store' });
    if (!r.ok) throw new Error('HTTP ' + r.status);
    const s = await r.json();

    lastDeviceContactTs = Date.now();
    setHeaderConnectionStatus('online', s.ap_ssid || '');
  } catch (e) {
    setHeaderConnectionStatus('offline');
    if (currentPage === 'calibration') {
      clearCalibrationSectionI();
    }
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
        'create-calibration-profile': () => createCalibrationProfile(),
        'select-calibration-profile': () => selectCalibrationProfile(),
        'activate-client': () => activateClientFromList(clientId),
        'deactivate-client': () => deactivateClientFromList(clientId),
      };
      if (actions[action]) actions[action]();
    }
  });

  contentArea.addEventListener('input', (event) => {
    setFormDirty();
    const target = event.target;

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
        const percent = getPercentForDb(dB);
        if (!isNaN(percent)) setOutputVolume(percent);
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
}



let browserTimeSeedSent = false;

async function seedDeviceTimeFromBrowser() {
  if (browserTimeSeedSent) return;
  browserTimeSeedSent = true;

  try {
    const epoch = Math.floor(Date.now() / 1000);
    const r = await fetch('/api/time/seed', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        epoch,
        tz_offset_min: -new Date().getTimezoneOffset(),
        source: 'browser'
      })
    });

    if (!r.ok) {
      console.warn('[TIME] Browser seed failed HTTP', r.status);
      return;
    }

    console.log('[TIME] Browser time seed sent');
  } catch (e) {
    console.warn('[TIME] Browser seed failed', e);
  }
}

// --- MAIN APP INITIALIZATION ---
document.addEventListener('DOMContentLoaded', async () => {
  await initClients();
  populateLanguageSelector();
  setupEventListeners();
  renderPage('clients', document.getElementById('nav-clients'));
  refreshSystemStatus();
  setInterval(refreshSystemStatus, 2000);
  startPresenceKeepalive();
  seedDeviceTimeFromBrowser();
  updateClock();
  setInterval(updateClock, 1000);
});

setInterval(() => {
  if (isCalibrationNetworkQuiet()) return;
  fetch('/api/presence/ping', { method: 'GET' }).catch(()=>{});
}, 5000);
window.addEventListener('beforeunload', () => {
  navigator.sendBeacon('/api/presence/leave'); // "lágy" release
});

// ================= MQTT (remote) ===========================
;(function(){
  const REMOTE_MQTT = {
    enabled: true,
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
  let mqttPausedForPlayback = false;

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
    if (!window.mqtt || !REMOTE_MQTT.enabled || mqttPausedForPlayback || isCalibrationNetworkQuiet()) return;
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
        if (mqttPausedForPlayback || isCalibrationNetworkQuiet()) return;
        try{ mqttPublish('presence/ping', {ui:'web', ts: Date.now(), ip: location.host || ''}); }catch(_){}
      }, 5000);
      // request a snapshot on connect
      if (!(mqttPausedForPlayback || isCalibrationNetworkQuiet())) {
        try{ mqttPublish('req/snapshot', {}); }catch(_){}
      }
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
  window.mqttPauseForPlayback = () => {
    mqttPausedForPlayback = true;
    try { if (mqttClient) mqttClient.end(true); } catch (_) {}
    mqttClient = null;
    mqttConnected = false;
  };
  window.mqttResumeAfterPlayback = () => {
    if (!REMOTE_MQTT.enabled) return;
    mqttPausedForPlayback = false;
    if (!mqttClient && !isCalibrationNetworkQuiet()) {
      try { connectMQTT(); } catch (_) {}
    }
  };
  window.mqttRequestSnapshot = () => { if (!isCalibrationNetworkQuiet()) { try{ mqttPublish('req/snapshot', {}); }catch(_){ } } };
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
