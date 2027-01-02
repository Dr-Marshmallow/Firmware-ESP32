#pragma once

#include <lvgl.h>

#include <functional>

#include "App.h"
#include "UiIcons.h"

// Stili dell'interfaccia. Le applicazioni creano i componenti con ui::skin(), che li disegna
// nello stile scelto dall'utente, e ne usano colori e caratteri.
namespace ui {
enum class Style : uint8_t { Classic, Mosaic, Dashboard, Metro, Pocket };
constexpr size_t kStyleCount = 5;

/// Valore non disponibile.
constexpr int kNoValue = -1;

enum class Level { Normal, Medium, High };
/// Soglie delle percentuali: 50 e 80.
Level levelOf(int percent);

struct Fonts {
    const lv_font_t* small;
    const lv_font_t* text;
    const lv_font_t* title;
    const lv_font_t* value;  ///< Valori in evidenza.
    const lv_font_t* huge;   ///< Solo cifre.
    const lv_font_t* smallIcon;
    const lv_font_t* icon;
    const lv_font_t* largeIcon;
};

struct Colors {
    lv_color_t background;
    lv_color_t text;
    lv_color_t muted;
    lv_color_t line;
    lv_color_t surface;    ///< Riquadri e parti spente.
    lv_color_t highlight;  ///< Messaggi da notare.
    lv_color_t onPhoto;    ///< Testo sopra il fondo nero delle foto.
};

/// Misure usate dalle applicazioni per disporre i componenti.
struct Metrics {
    int32_t header;  ///< Altezza della barra con il titolo.
    int32_t tabs;    ///< Altezza delle schede in basso.
    int32_t padding;
    int32_t gap;
    int32_t radius;
};

/// Brano in riproduzione. Senza `row` lo stile non ha posto per mostrarlo.
struct TrackView {
    static constexpr int32_t kCover = 40;  ///< Lato della copertina.
    lv_obj_t* row = nullptr;
    lv_obj_t* cover = nullptr;
    lv_obj_t* title = nullptr;
    lv_obj_t* artist = nullptr;
};

struct Slider {
    lv_obj_t* slider = nullptr;
    lv_obj_t* value = nullptr;
    const char* name = "";
};

/// Valore di sola lettura: una barra, un quadrante o un riquadro che si riempie.
struct Meter {
    lv_obj_t* bar = nullptr;
    lv_obj_t* value = nullptr;
    lv_obj_t* temperature = nullptr;
    lv_obj_t* note = nullptr;
};

struct MonitorPage {
    lv_obj_t* gauges = nullptr;
    lv_obj_t* limits = nullptr;
    lv_obj_t* limitsTitle = nullptr;
};

/// Suggerimento: un'azione e il suo effetto. Il testo può mancare.
struct Hint {
    const char* title;
    const char* text;
};

/// Fonometro: il livello attuale, il riepilogo e lo spazio per il grafico.
struct SoundView {
    lv_obj_t* level = nullptr;
    lv_obj_t* unit = nullptr;
    lv_obj_t* description = nullptr;
    lv_obj_t* low = nullptr;
    lv_obj_t* high = nullptr;  ///< Se manca, `low` mostra entrambi i valori.
    lv_obj_t* dial = nullptr;  ///< Quadrante, se c'è.
    lv_obj_t* plot = nullptr;
};

/// Crea il pulsante di un'applicazione della schermata principale.
using TileFactory = std::function<lv_obj_t*(lv_obj_t* parent, size_t index)>;

/// La classe base è lo stile Classica.
class Skin {
public:
    virtual ~Skin() = default;

    const char* name;
    lv_color_t swatch[4];  ///< Sfondo e tre colori, per l'anteprima.
    Fonts fonts;
    Colors colors;
    Metrics metrics;

    Skin();

    /// Imposta il tema di LVGL.
    virtual void activate();
    /// Colore di base per l'applicazione che si sta aprendo; nullptr per la principale.
    virtual void enter(const char* appId) { (void)appId; }
    virtual lv_color_t accent() const { return lv_palette_main(LV_PALETTE_BLUE); }
    virtual lv_color_t levelColor(Level level) const;

    // --- Struttura ---
    /// Barra con il titolo. Restituisce il tasto Indietro, che manca nella principale.
    virtual lv_obj_t* createHeader(lv_obj_t* screen, const char* title, bool back);
    virtual void fillHome(lv_obj_t* content, const AppDescriptor* apps, size_t count,
                          const TileFactory& newTile);

    /// Gruppo con un titolo: restituisce il contenitore da riempire. Il gruppo intero è suo padre.
    virtual lv_obj_t* createSection(lv_obj_t* parent, const char* title, bool framed,
                                    lv_obj_t** titleLabel = nullptr);

    /// Testo a tutta larghezza.
    virtual lv_obj_t* createText(lv_obj_t* parent, const char* text);

    /// Avviso al centro dello schermo.
    virtual lv_obj_t* createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                                   const char* text);

    // --- Pulsanti ---
    /// Pulsante con un testo centrato. Quelli di lv_button_create() hanno lo stesso aspetto.
    virtual lv_obj_t* createButton(lv_obj_t* parent, const char* text);
    /// Aspetto meno evidente, che distingue lo stato LV_STATE_CHECKED.
    virtual void makeSecondary(lv_obj_t* button);
    /// Pulsante delle impostazioni che apre uno strumento.
    virtual lv_obj_t* createTool(lv_obj_t* parent, const char* text);
    /// Pulsante della griglia di applicazioni del PC.
    virtual lv_obj_t* createAppButton(lv_obj_t* parent, const char* text, size_t index);
    /// Misure della griglia che li contiene.
    virtual int32_t appGap() const;
    virtual int32_t appPadding() const { return appGap(); }
    virtual int appColumns() const;
    /// Altezza di ogni pulsante; `fitting` è quella che riempie la pagina.
    virtual int32_t appHeight(int32_t fitting) const { return (void)fitting, 52; }
    /// Scelta dell'orientamento: quattro pulsanti con LV_STATE_CHECKED su quello attivo.
    virtual void createOrientations(lv_obj_t* parent, const char* const (&names)[4],
                                    lv_obj_t* (&buttons)[4]);
    /// Voce di un elenco a tutta larghezza; `last` è l'ultima.
    virtual lv_obj_t* createChoice(lv_obj_t* parent, const char* text, size_t index, bool last);
    /// Spazio tra le voci di un elenco.
    virtual int32_t choiceGap() const { return metrics.gap; }
    /// Riga dell'elenco degli stili, con l'anteprima dei colori di `style`.
    lv_obj_t* createStyleRow(lv_obj_t* parent, const Skin& style, bool checked);
    /// Pulsante di scatto della fotocamera, da 56 pixel di lato.
    virtual lv_obj_t* createShutter(lv_obj_t* parent);
    /// Se vero, il pulsante di scatto occupa tutta la fascia libera.
    virtual bool wideShutter() const { return false; }

    // --- PC Deck ---
    lv_obj_t* createTabs(lv_obj_t* parent);
    virtual lv_dir_t tabsSide() const { return LV_DIR_BOTTOM; }
    virtual int32_t sideTabsWidth() const { return 0; }
    /// Da chiamare dopo avere aggiunto le schede.
    virtual void finishTabs(lv_obj_t* tabs);
    virtual MonitorPage fillMonitor(lv_obj_t* page);
    virtual Meter createGauge(lv_obj_t* parent, const char* name);
    virtual Meter createLimit(lv_obj_t* parent, const char* name);
    virtual void showMeter(const Meter& meter, int percent, int temperature = kNoValue);
    virtual void showNote(const Meter& meter, const char* text);
    /// Prepara la scheda Media e restituisce il contenitore dei cursori.
    virtual lv_obj_t* fillMedia(lv_obj_t* page);
    virtual lv_obj_t* createMediaKeys(lv_obj_t* page);
    /// Tasto multimediale. Restituisce l'etichetta con il simbolo.
    virtual lv_obj_t* createMediaKey(lv_obj_t* keys, const char* symbol, bool main);
    virtual const char* playPauseSymbol() const { return LV_SYMBOL_PLAY LV_SYMBOL_PAUSE; }
    /// Riga nascosta in cima alla scheda Media con il brano, solo in verticale.
    virtual TrackView createTrack(lv_obj_t* page);
    /// Mostra la riga del brano: cursori e tasti le lasciano un po' di posto.
    virtual void showTrack(const TrackView& track, lv_obj_t* keys, bool shown);
    virtual lv_obj_t* createPad(lv_obj_t* page);
    /// Riempie `pad` con i suggerimenti, al posto dei precedenti.
    virtual void showHints(lv_obj_t* pad, const Hint* hints, size_t count);

    // --- Cursori ---
    /// `media` distingue quelli della scheda Media da quello delle impostazioni.
    virtual Slider createSlider(lv_obj_t* parent, const char* name, const char* symbol,
                                int32_t min, int32_t max, bool media);
    virtual void showSlider(const Slider& slider, int value);

    // --- Altro ---
    /// Altezza, cornice e maniglia delle barre colorate del LED.
    virtual void styleColorSlider(lv_obj_t* slider);
    /// Riquadro con il colore del LED.
    virtual void styleSwatch(lv_obj_t* swatch);
    /// Messaggio sopra un gioco in corso.
    virtual void styleOverlay(lv_obj_t* label);
    /// Avviso di un errore.
    virtual void styleAlert(lv_obj_t* label);
    /// Testo a destra del titolo, per una schermata che ne ha appena creato la barra.
    lv_obj_t* createHeaderNote(lv_obj_t* screen, const lv_font_t* font, int32_t width);
    /// Simbolo piccolo nell'angolo di un pulsante.
    void addCornerSymbol(lv_obj_t* button, const char* symbol) const;
    /// Fascia in cima allo schermo con un avviso; `urgent` se aspetta l'utente.
    virtual lv_obj_t* createBanner(lv_obj_t* parent, const char* symbol, const char* title,
                                   const char* text, bool urgent);
    /// Informazione di una sola riga: restituisce l'etichetta da passare a showFact().
    virtual lv_obj_t* createFact(lv_obj_t* parent, const char* name, size_t index);
    virtual void showFact(lv_obj_t* fact, const char* name, const char* value);
    /// Contenitore delle informazioni.
    virtual lv_obj_t* createFacts(lv_obj_t* parent);
    virtual SoundView createSoundView(lv_obj_t* parent);
    virtual void showSound(const SoundView& view, int decibels, const char* description);
    /// Minimo e massimo del periodo mostrato.
    virtual void showSoundRange(const SoundView& view, int low, int high);
    /// Se vero, il grafico del fonometro è a barre.
    virtual bool barPlot() const { return false; }
    /// Striscia con il nome della foto.
    virtual void styleCaption(lv_obj_t* label);

protected:
    Skin(const char* name, const Fonts& fonts, const Colors& colors, const Metrics& metrics);
};

/// Livello di un rumore: le soglie sono 70 e 85 dB.
Level soundLevel(int decibels);

/// Parte comune agli stili che non usano il tema predefinito di LVGL.
class FlatSkin : public Skin {
public:
    using Skin::Skin;
    void activate() override;
    lv_obj_t* createHeader(lv_obj_t* screen, const char* title, bool back) override;
    lv_obj_t* createSection(lv_obj_t* parent, const char* title, bool framed,
                            lv_obj_t** titleLabel = nullptr) override;
    lv_obj_t* createText(lv_obj_t* parent, const char* text) override;
    lv_obj_t* createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                           const char* text) override;
    void makeSecondary(lv_obj_t*) override {}
    lv_obj_t* createTool(lv_obj_t* parent, const char* text) override;
    lv_obj_t* createAppButton(lv_obj_t* parent, const char* text, size_t index) override;
    lv_obj_t* createChoice(lv_obj_t* parent, const char* text, size_t index, bool last) override;
    void finishTabs(lv_obj_t* tabs) override;
    MonitorPage fillMonitor(lv_obj_t* page) override;
    Meter createLimit(lv_obj_t* parent, const char* name) override;
    void showMeter(const Meter& meter, int percent, int temperature = kNoValue) override;
    void showNote(const Meter& meter, const char* text) override;
    lv_obj_t* fillMedia(lv_obj_t* page) override;
    lv_obj_t* createMediaKeys(lv_obj_t* page) override;
    lv_obj_t* createMediaKey(lv_obj_t* keys, const char* symbol, bool main) override;
    const char* playPauseSymbol() const override { return UI_SYMBOL_PLAY_PAUSE; }
    TrackView createTrack(lv_obj_t* page) override;
    void showTrack(const TrackView& track, lv_obj_t* keys, bool shown) override;
    lv_obj_t* createPad(lv_obj_t* page) override;
    Slider createSlider(lv_obj_t* parent, const char* name, const char* symbol, int32_t min,
                        int32_t max, bool media) override;
    void showSlider(const Slider& slider, int value) override;
    void styleColorSlider(lv_obj_t* slider) override;
    int32_t appGap() const override { return metrics.gap; }
    int32_t appPadding() const override { return metrics.padding; }
    /// Le schede su un lato lasciano posto a due colonne.
    int appColumns() const override { return tabsSide() == LV_DIR_BOTTOM ? Skin::appColumns() : 2; }
    int32_t appHeight(int32_t fitting) const override { return LV_MAX(fitting, 38); }
    void showHints(lv_obj_t* pad, const Hint* hints, size_t count) override;
    void styleSwatch(lv_obj_t* swatch) override;
    void styleOverlay(lv_obj_t* label) override;
    void styleAlert(lv_obj_t* label) override;
    lv_obj_t* createFacts(lv_obj_t* parent) override;
    lv_obj_t* createFact(lv_obj_t* parent, const char* name, size_t index) override;
    void showFact(lv_obj_t* fact, const char* name, const char* value) override;
    SoundView createSoundView(lv_obj_t* parent) override;
    void showSound(const SoundView& view, int decibels, const char* description) override;
    void showSoundRange(const SoundView& view, int low, int high) override;
    void styleCaption(lv_obj_t* label) override;

protected:
    /// Barre colorate del LED.
    struct KnobLook {
        int32_t track, width, height, border, outline, radius;
        lv_color_t borderColor, outlineColor;
    };

    /// Aspetto dei pulsanti, usato dal tema.
    virtual void styleButtons(lv_style_t& normal, lv_style_t& pressed, lv_style_t& checked,
                              lv_style_t& disabled) = 0;
    /// Disegna il fondo di una scheda; `index` vale 0 per la prima.
    virtual void drawTab(lv_layer_t* layer, const lv_area_t& area, bool active, bool first,
                         bool last) = 0;
    virtual lv_color_t tabTextColor(bool active) const = 0;
    virtual void styleTabBar(lv_obj_t* bar) { (void)bar; }
    virtual void placeTabLabel(lv_obj_t* label) { lv_obj_center(label); }
    /// Chiamato per ogni pulsante creato.
    virtual void decorateButton(lv_obj_t* button) { (void)button; }
    /// Barra di sola lettura piena fino a `percent`.
    virtual void drawBar(lv_layer_t* layer, const lv_area_t& area, int percent) = 0;
    /// Cursore: `at` è il centro della maniglia, in verticale se l'area è più alta che larga.
    virtual void drawSlider(lv_layer_t* layer, lv_obj_t* slider, const lv_area_t& area,
                            int32_t at) = 0;
    /// Spazio ai lati del cursore occupato da mezza maniglia.
    virtual int32_t sliderInset() const = 0;
    virtual KnobLook knobLook() const = 0;
    virtual lv_color_t headerColor() const { return colors.background; }
    virtual lv_color_t sectionColor() const { return colors.text; }
    virtual lv_color_t headerTextColor() const { return colors.text; }
    virtual lv_color_t backColor() const { return headerTextColor(); }

    lv_obj_t* createBar(lv_obj_t* parent, int32_t width, int32_t height);
    lv_obj_t* createSliderObject(lv_obj_t* parent, int32_t min, int32_t max);
    lv_obj_t* createLabel(lv_obj_t* parent, const char* text, const lv_font_t* font) const;
    /// Riga con il nome a sinistra e il valore a destra, che viene restituito.
    lv_obj_t* createValueRow(lv_obj_t* parent, const char* name, const lv_font_t* nameFont,
                             const lv_font_t* valueFont, const char* symbol = nullptr) const;
    /// Pulsante con un'icona e un testo sulla stessa riga.
    lv_obj_t* createOption(lv_obj_t* parent, const char* symbol, const char* text) const;
    /// Mette "dB" accanto al valore, sulla stessa linea di base.
    void placeUnit(const SoundView& view) const;
    /// Linea di separazione.
    void addLine(lv_obj_t* parent, bool vertical = false) const;

    bool sliderSymbols_ = false;  ///< Mostra il simbolo accanto al nome dei cursori.

    lv_style_t screen_;
    lv_style_t scrollbar_;
    lv_style_t normal_;
    lv_style_t pressed_;
    lv_style_t checked_;
    lv_style_t disabled_;
    bool ready_ = false;

private:
    static void applyTheme(lv_theme_t* theme, lv_obj_t* obj);
    static void onDrawBar(lv_event_t* event);
    static void onDrawSlider(lv_event_t* event);
    static void onDrawTab(lv_event_t* event);
};

/// Stile in uso.
Skin& skin();
Style style();
Skin& skinOf(Style style);

/// Cambia stile. Se l'interfaccia è già pronta, la ricrea chi ha chiamato onStyleChanged().
void setStyle(Style style);
/// Dal valore salvato; quelli sconosciuti diventano Classica.
Style styleFromInt(int value);
void onStyleChanged(std::function<void()> handler);

/// Larghezza in pixel di una riga di testo.
int32_t textWidth(const char* text, const lv_font_t* font);

/// Griglia di `columns` per `rows` celle uguali, che riempiono `obj`.
void setGrid(lv_obj_t* obj, int columns, int rows, int32_t gap);
/// Mette un oggetto nella cella `index`, contando per righe.
void placeInGrid(lv_obj_t* obj, size_t index, int columns);

/// Icone delle quattro orientazioni, nell'ordine delle rotazioni.
extern const char* const kOrientationSymbols[4];

/// Icona di un'applicazione nello stile attuale.
const char* appSymbol(const AppDescriptor& app);

Skin& mosaicSkin();
Skin& dashboardSkin();
Skin& metroSkin();
Skin& pocketSkin();
}  // namespace ui
