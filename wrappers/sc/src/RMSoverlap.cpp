#include "SC_PlugIn.h"
#include "rms_analyzer.h" // Your C++ RMSAnalyzer
#include "windowing.h"    // Your Windowing enums

// InterfaceTable contains pointers to functions in the host (server).
static InterfaceTable *ft;

// Declare struct to hold unit generator state
struct RMSoverlap : public Unit {
    RMSAnalyzer* m_analyzer;
    float m_fbuf_win_size; // For storing window size if set as float
    float m_fbuf_hop_size; // For storing hop size if set as float

    // Parameters (can be set at initialization or via control inputs)
    // These are stored to re-initialize the analyzer if needed,
    // though for simplicity, we'll start with init-time params.
    int    m_initial_window_size;
    int    m_initial_hop_size;
    Windowing::Type m_initial_win_type;
    float  m_initial_zero_padding_factor;
    Windowing::Alignment m_initial_win_align;
    RMSAnalyzer::NormalizationType m_initial_norm_type;
    float  m_initial_fixed_norm_multiplier;
};

// Forward declarations of UGen functions
static void RMSoverlap_Ctor(RMSoverlap* unit);
static void RMSoverlap_Dtor(RMSoverlap* unit);
static void RMSoverlap_next_a(RMSoverlap* unit, int inNumSamples);

// --- Helper function to map float to Windowing::Type ---
// This is a simplified version. You might want to expand it or use symbols.
static Windowing::Type float_to_window_type(float f) {
    int val = static_cast<int>(f);
    switch (val) {
        case 0: return Windowing::Type::RECTANGULAR;
        case 1: return Windowing::Type::HANNING;
        case 2: return Windowing::Type::TRIANGULAR;
        case 3: return Windowing::Type::HAMMING;
        case 4: return Windowing::Type::BLACKMAN;
        case 5: return Windowing::Type::COSINE;
        default: return Windowing::Type::RECTANGULAR; // Default
    }
}

// --- UGen Constructor ---
void RMSoverlap_Ctor(RMSoverlap* unit) {
    // Set the calculation function for audio rate processing
    SETCALC(RMSoverlap_next_a);

    // --- Get arguments passed from SuperCollider ---
    // Arg 0: Input audio signal (handled by IN macro later)
    // Arg 1: Window Size (int)
    // Arg 2: Hop Size (int)
    // Arg 3: Window Type (float, mapped to enum)
    // Arg 4: Zero Padding Factor (float)
    // Arg 5: Window Alignment (float, 0=Left, 1=Center, 2=Right - simplified)
    // Arg 6: Normalization Type (float, mapped to enum - simplified)
    // Arg 7: Fixed Normalization Multiplier (float)

    unit->m_initial_window_size = static_cast<int>(IN0(1));
    unit->m_initial_hop_size    = static_cast<int>(IN0(2));
    unit->m_initial_win_type    = float_to_window_type(IN0(3)); // Simplified mapping
    unit->m_initial_zero_padding_factor = IN0(4);
    
    float align_float = IN0(5);
    if (align_float == 1.0f) unit->m_initial_win_align = Windowing::Alignment::CENTER;
    else if (align_float == 2.0f) unit->m_initial_win_align = Windowing::Alignment::RIGHT;
    else unit->m_initial_win_align = Windowing::Alignment::LEFT;

    float norm_type_float = IN0(6); // Simplified mapping
    // Example: 0=WINDOW_OVERLAP_RMS, 1=NONE, etc. Needs proper mapping.
    if (norm_type_float == 1.0f) unit->m_initial_norm_type = RMSAnalyzer::NormalizationType::NONE;
    else unit->m_initial_norm_type = RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS; // Default

    unit->m_initial_fixed_norm_multiplier = IN0(7);

    // --- Validate parameters ---
    if (unit->m_initial_window_size <= 0) {
        unit->m_initial_window_size = 1024; // Default
        if(ft->fPrint) ft->fPrint("RMSoverlap: Invalid window size, defaulting to %d\n", unit->m_initial_window_size);
    }
    if (unit->m_initial_hop_size <= 0) {
        unit->m_initial_hop_size = unit->m_initial_window_size / 2; // Default
         if(ft->fPrint) ft->fPrint("RMSoverlap: Invalid hop size, defaulting to %d\n", unit->m_initial_hop_size);
    }
     if (unit->m_initial_hop_size > unit->m_initial_window_size) {
        unit->m_initial_hop_size = unit->m_initial_window_size;
        if(ft->fPrint) ft->fPrint("RMSoverlap: Hop size > window size, setting hop to window size (%d)\n", unit->m_initial_hop_size);
    }


    // --- Initialize the RMSAnalyzer ---
    // Assuming block size is available via BUFLENGTH. For UGens, it's context-dependent.
    // Server block size is unit->mRate->mBufLength, but this might not be available at Ctor time
    // or might change. RMSAnalyzer needs to be robust or reconfigurable.
    // For now, let's assume a common block size like 64.
    // A more robust solution would involve querying server block size or making RMSAnalyzer adaptable.
    int sc_block_size = unit->mRate->mBufLength; // Typically 64 for audio rate

    unit->m_analyzer = new RMSAnalyzer(
        unit->m_initial_window_size,
        unit->m_initial_hop_size,
        unit->m_initial_win_type,
        unit->m_initial_zero_padding_factor,
        unit->m_initial_win_align,
        unit->m_initial_norm_type,
        unit->m_initial_fixed_norm_multiplier,
        sc_block_size // Pass SuperCollider's block size
    );

    if (!unit->m_analyzer) {
        if(ft->fPrint) ft->fPrint("RMSoverlap: Failed to create RMSAnalyzer instance!\n");
        SETCALC(ClearUnitOutputs); // Silence output if analyzer fails
        return;
    }
    
    unit->m_fbuf_win_size = unit->m_initial_window_size; // Store for potential future use
    unit->m_fbuf_hop_size = unit->m_initial_hop_size;   // Store for potential future use

    // Calculate one sample of output (important for UGen initialization)
    RMSoverlap_next_a(unit, 1);
}

// --- UGen Destructor ---
void RMSoverlap_Dtor(RMSoverlap* unit) {
    if (unit->m_analyzer) {
        delete unit->m_analyzer;
        unit->m_analyzer = nullptr;
    }
}

// --- UGen Calculation Function (Audio Rate) ---
void RMSoverlap_next_a(RMSoverlap* unit, int inNumSamples) {
    // Get input audio samples (channel 0)
    float* in = IN(0);
    // Get output buffer (channel 0)
    float* out = OUT(0);

    if (!unit->m_analyzer) {
        // Analyzer not initialized, output silence
        for (int i = 0; i < inNumSamples; ++i) {
            out[i] = 0.0f;
        }
        return;
    }

    // Check if block size changed (a more advanced scenario for dynamic reconfiguration)
    // For now, we assume block size given at Ctor is fixed for the UGen's lifetime.
    // If RMSAnalyzer needs to adapt to block size changes, it would require a method like:
    // if (unit->m_analyzer->getBlockSize() != inNumSamples) {
    //     unit->m_analyzer->setBlockSize(inNumSamples);
    // }

    // Process audio using the RMSAnalyzer
    // The RMSAnalyzer::process method should be:
    // void process(const float* input, float* output, int numSamples);
    unit->m_analyzer->process(in, out, inNumSamples);
}

// --- Plugin Load Function ---
// This is called by SuperCollider when the plugin is loaded
PluginLoad(RMSoverlapUGens) {
    ft = inTable; // Store interface table
    DefineDtorUnit(RMSoverlap); // Register UGen with constructor and destructor
}
