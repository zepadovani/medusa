/**
 * @file rmsoverlap~.cpp
 * @brief Max/MSP wrapper for RMSAnalyzer
 */

#include "ext.h"        // Standard Max include, always required
#include "ext_obex.h"   // Required for "new" style objects
#include "z_dsp.h"      // Required for MSP objects
#include "rms_analyzer.h" // Include your C++ RMSAnalyzer
#include "windowing.h"  // For Windowing::Type and Windowing::Alignment

#include <string>
#include <vector>
#include <algorithm> // For std::min, std::max

// Define a C-style struct to hold the C++ object and Max state
typedef struct _rmsoverlap_max {
    t_pxobject ob;         // The object itself (t_pxobject in MSP)
    RMSAnalyzer* analyzer; // Pointer to the C++ RMSAnalyzer object
    
    // Parameters stored in the Max object, mirroring RMSAnalyzer's state
    // to allow for deferred initialization until DSP is on or for messages
    // received before DSP setup.
    long x_window_size;
    long x_hop_size;
    Windowing::Type x_win_type;
    double x_zero_padding_factor; // Max typically uses double for floats in messages
    Windowing::Alignment x_win_align;
    RMSAnalyzer::NormalizationType x_norm_type;
    double x_fixed_norm_multiplier;

    // Max outlets: first for signal, second for list messages
    void *m_outlet_rms; 
    void *m_outlet_list;

    // Buffers for float/double conversion in perform routine
    std::vector<float> m_temp_input_buffer;
    std::vector<float> m_temp_output_buffer;

} t_rmsoverlap_max;

// Method prototypes
void *rmsoverlap_max_new(t_symbol *s, long argc, t_atom *argv);
void rmsoverlap_max_free(t_rmsoverlap_max *x);
void rmsoverlap_max_assist(t_rmsoverlap_max *x, void *b, long m, long a, char *s);
void rmsoverlap_max_dsp64(t_rmsoverlap_max *x, t_object *dsp64, short *count, double samplerate, long maxvectorsize, long flags);
void rmsoverlap_max_perform64(t_rmsoverlap_max *x, t_object *dsp64, double **ins, long numins, double **outs, long numouts, long sampleframes, long flags, void *userparam);

// Custom message methods (prototypes)
void rmsoverlap_max_window(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv);
void rmsoverlap_max_winalign(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv);
void rmsoverlap_max_zeropadding(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv);
void rmsoverlap_max_normalize(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv);
void rmsoverlap_max_get_window(t_rmsoverlap_max *x);
void rmsoverlap_max_get_window_sum(t_rmsoverlap_max *x);
void rmsoverlap_max_get_norm_vals(t_rmsoverlap_max *x);

// Global class pointer
static t_class *s_rmsoverlap_max_class = nullptr;

// --- Helper Functions (similar to PD wrapper) ---
// Helper function to convert string/symbol to Windowing::Type
static Windowing::Type atom_to_window_type(t_atom *ap) {
    if (atom_gettype(ap) == A_SYM) {
        std::string str = atom_getsym(ap)->s_name;
        if (str == "rect" || str == "rectangular") return Windowing::Type::RECTANGULAR;
        if (str == "hann" || str == "hanning") return Windowing::Type::HANNING;
        if (str == "tri" || str == "triangular") return Windowing::Type::TRIANGULAR;
        if (str == "hamm" || str == "hamming") return Windowing::Type::HAMMING;
        if (str == "black" || str == "blackman") return Windowing::Type::BLACKMAN;
        if (str == "cos" || str == "cosine") return Windowing::Type::COSINE;
    } else if (atom_gettype(ap) == A_LONG) { // Max uses A_LONG for integers
        long val = atom_getlong(ap);
        if (val == 0) return Windowing::Type::RECTANGULAR;
        if (val == 1) return Windowing::Type::HANNING;
        // ... add other numeric cases if desired
    }
    object_post((t_object*)nullptr, "rmsoverlap~: unknown window type, defaulting to rectangular");
    return Windowing::Type::RECTANGULAR;
}

// Helper function to convert string/symbol to Windowing::Alignment
static Windowing::Alignment atom_to_window_alignment(t_atom *ap) {
    if (atom_gettype(ap) == A_SYM) {
        std::string str = atom_getsym(ap)->s_name;
        if (str == "l" || str == "left") return Windowing::Alignment::LEFT;
        if (str == "c" || str == "center") return Windowing::Alignment::CENTER;
        if (str == "r" || str == "right") return Windowing::Alignment::RIGHT;
    } else if (atom_gettype(ap) == A_LONG) {
        long val = atom_getlong(ap);
        if (val == 0) return Windowing::Alignment::LEFT;
        // ... add other numeric cases
    }
    object_post((t_object*)nullptr, "rmsoverlap~: unknown window alignment, defaulting to left");
    return Windowing::Alignment::LEFT;
}

// Helper function to convert string/symbol to RMSAnalyzer::NormalizationType
static RMSAnalyzer::NormalizationType atom_to_normalization_type(t_atom *ap) {
    if (atom_gettype(ap) == A_SYM) {
        std::string str = atom_getsym(ap)->s_name;
        if (str == "win_rms") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS;
        if (str == "win_mean") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_MEAN;
        if (str == "win_vals") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_VALS;
        if (str == "overlap_inverse" || str == "overlap") return RMSAnalyzer::NormalizationType::OVERLAP_INVERSE;
        if (str == "fixed") return RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER;
        if (str == "none") return RMSAnalyzer::NormalizationType::NONE;
    } else if (atom_gettype(ap) == A_LONG) {
        long val = atom_getlong(ap);
        if (val == 0) return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS;
        // ... add other numeric cases
    }
     object_post((t_object*)nullptr, "rmsoverlap~: unknown normalization type, defaulting to win_rms");
    return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS;
}


// --- Max Object Lifecycle & DSP ---

void ext_main(void *r) {
    t_class *c = class_new("rmsoverlap~", (method)rmsoverlap_max_new, (method)rmsoverlap_max_free,
                           (long)sizeof(t_rmsoverlap_max), 0L, A_GIMME, 0);

    class_addmethod(c, (method)rmsoverlap_max_dsp64, "dsp64", A_CANT, 0);
    class_addmethod(c, (method)rmsoverlap_max_assist, "assist", A_CANT, 0);
    
    // Custom messages
    class_addmethod(c, (method)rmsoverlap_max_window, "window", A_GIMME, 0);
    class_addmethod(c, (method)rmsoverlap_max_winalign, "winalign", A_GIMME, 0);
    class_addmethod(c, (method)rmsoverlap_max_zeropadding, "zeropadding", A_GIMME, 0); // A_FLOAT for factor? or GIMME for factor + align
    class_addmethod(c, (method)rmsoverlap_max_normalize, "normalize", A_GIMME, 0);
    class_addmethod(c, (method)rmsoverlap_max_get_window, "get_window", 0); // No args
    class_addmethod(c, (method)rmsoverlap_max_get_window_sum, "get_window_sum", 0);
    class_addmethod(c, (method)rmsoverlap_max_get_norm_vals, "get_norm_vals", 0);

    // Add float message for direct setting of hop_size or other primary param if desired
    // class_addmethod(c, (method)rmsoverlap_max_float, "float", A_FLOAT, 0); 


    class_dspinit(c); // Initialize class for MSP
    class_register(CLASS_BOX, c);
    s_rmsoverlap_max_class = c;

    post("rmsoverlap~ (C++ Max wrapper) loaded");
}

void *rmsoverlap_max_new(t_symbol *s, long argc, t_atom *argv) {
    t_rmsoverlap_max *x = (t_rmsoverlap_max *)object_alloc(s_rmsoverlap_max_class);

    if (x) {
        dsp_setup((t_pxobject *)x, 1); // 1 signal inlet

        // Initialize parameters to defaults
        x->x_window_size = 1024;
        x->x_hop_size = 512;
        x->x_win_type = Windowing::Type::RECTANGULAR;
        x->x_zero_padding_factor = 0.0;
        x->x_win_align = Windowing::Alignment::LEFT;
        x->x_norm_type = RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS;
        x->x_fixed_norm_multiplier = 1.0;
        x->analyzer = nullptr;

        // Parse arguments: [win_size] [hop_size] [win_type_sym] [pad_factor_float] [win_align_sym]
        if (argc > 0 && atom_gettype(argv) == A_LONG) {
            x->x_window_size = atom_getlong(argv);
        }
        if (argc > 1 && atom_gettype(argv + 1) == A_LONG) {
            x->x_hop_size = atom_getlong(argv + 1);
        }
        if (argc > 2 && atom_gettype(argv + 2) == A_SYM) {
            x->x_win_type = atom_to_window_type(argv + 2);
        }
        if (argc > 3 && atom_gettype(argv + 3) == A_FLOAT) { // A_FLOAT for Max
            x->x_zero_padding_factor = atom_getfloat(argv + 3);
        }
        if (argc > 4 && atom_gettype(argv + 4) == A_SYM) {
            x->x_win_align = atom_to_window_alignment(argv + 4);
        }
        
        // Validate parameters
        if (x->x_window_size <= 0) x->x_window_size = 1024;
        if (x->x_hop_size <= 0) x->x_hop_size = 512;
        if (x->x_hop_size > x->x_window_size) x->x_hop_size = x->x_window_size;
        if (x->x_zero_padding_factor < 0.0) x->x_zero_padding_factor = 0.0;
        if (x->x_zero_padding_factor >= 1.0) x->x_zero_padding_factor = 0.999;


        x->m_outlet_list = listout((t_object *)x); // Outlet for lists
        x->m_outlet_rms = outlet_new((t_object *)x, "signal"); // Signal outlet
    }
    return (x);
}

void rmsoverlap_max_free(t_rmsoverlap_max *x) {
    dsp_free((t_pxobject *)x); // Important for MSP objects
    if (x->analyzer) {
        delete x->analyzer;
        x->analyzer = nullptr;
    }
    // Outlets are freed by Max
}

void rmsoverlap_max_assist(t_rmsoverlap_max *x, void *b, long m, long a, char *s) {
    if (m == ASSIST_INLET) {
        snprintf(s, 256, "Signal Input / Messages"); 
    } else { // ASSIST_OUTLET
        if (a == 0) {
            snprintf(s, 256, "RMS Signal Output");
        } else if (a == 1) {
            snprintf(s, 256, "List Output (get_window, etc.)");
        }
    }
}

void rmsoverlap_max_dsp64(t_rmsoverlap_max *x, t_object *dsp64, short *count, double samplerate, long maxvectorsize, long flags) {
    // Delete old analyzer if it exists (e.g. samplerate change)
    if (x->analyzer) {
        delete x->analyzer;
    }
    // Create RMSAnalyzer instance with current parameters and Max's block size / sample rate
    // Note: Max uses double for samplerate. RMSAnalyzer uses float internally.
    // Block size is maxvectorsize.
    x->analyzer = new RMSAnalyzer(
        static_cast<int>(x->x_window_size),
        static_cast<int>(x->x_hop_size),
        x->x_win_type,
        static_cast<float>(x->x_zero_padding_factor),
        x->x_win_align,
        x->x_norm_type,
        static_cast<float>(x->x_fixed_norm_multiplier),
        static_cast<int>(maxvectorsize) 
    );
    // todo: check if analyzer was successfully created

    // Resize temp buffers for perform routine
    try {
        x->m_temp_input_buffer.resize(maxvectorsize);
        x->m_temp_output_buffer.resize(maxvectorsize);
    } catch (const std::bad_alloc& e) {
        object_error((t_object*)x, "Failed to allocate temporary buffers for audio processing: %s", e.what());
        // Optionally, prevent DSP chain addition if buffers are essential and failed to allocate
        return; 
    }

    object_method(dsp64, gensym("dsp_add64"), x, rmsoverlap_max_perform64, 0, NULL);
}

void rmsoverlap_max_perform64(t_rmsoverlap_max *x, t_object *dsp64, double **ins, long numins, double **outs, long numouts, long sampleframes, long flags, void *userparam) {
    if (!x->analyzer || numins < 1 || numouts < 1) {
        // Output silence if analyzer not ready or not enough I/O
        double *out = outs[0];
        for (long i = 0; i < sampleframes; ++i) {
            out[i] = 0.0;
        }
        return;
    }

    double *in_signal = ins[0];
    double *out_signal = outs[0];
    long n = sampleframes;

    // Ensure temp buffers are adequately sized (should be by dsp64, but good practice to check)
    if (x->m_temp_input_buffer.size() < n || x->m_temp_output_buffer.size() < n) {
        // This case should ideally not be hit if dsp64 resizes them correctly.
        // If it does, it indicates a potential issue or a change in vector size not preceded by dsp_compile/dsp64.
        // For safety, output silence or try to resize, though resizing here might be too late/slow.
        object_error((t_object*)x, "Temporary audio buffers undersized in perform routine.");
        for (long i = 0; i < n; ++i) {
            out_signal[i] = 0.0;
        }
        return;
    }

    // Max uses double**, RMSAnalyzer uses float*. Need a temporary buffer.
    float* input_float_ptr = x->m_temp_input_buffer.data();
    float* output_float_ptr = x->m_temp_output_buffer.data();

    for (long i = 0; i < n; ++i) {
        input_float_ptr[i] = static_cast<float>(in_signal[i]);
    }

    x->analyzer->process(input_float_ptr, output_float_ptr, static_cast<int>(n));

    for (long i = 0; i < n; ++i) {
        out_signal[i] = static_cast<double>(output_float_ptr[i]);
    }
}

// --- Custom Message Handlers ---

void rmsoverlap_max_window(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv) {
    if (argc > 0) {
        x->x_win_type = atom_to_window_type(argv);
        if (x->analyzer) {
            x->analyzer->setWindowType(x->x_win_type);
        }
    } else {
        object_error((t_object *)x, "window method requires a symbol or number argument");
    }
}

void rmsoverlap_max_winalign(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv) {
    if (argc > 0) {
        x->x_win_align = atom_to_window_alignment(argv);
        if (x->analyzer) {
            // RMSAnalyzer's setZeroPadding also sets alignment
            x->analyzer->setZeroPadding(static_cast<float>(x->x_zero_padding_factor), x->x_win_align);
        }
    } else {
        object_error((t_object *)x, "winalign method requires a symbol or number argument");
    }
}

void rmsoverlap_max_zeropadding(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv) {
    // Expects: zeropadding [factor_float] <optional_align_symbol_or_int>
    if (argc > 0 && atom_gettype(argv) == A_FLOAT) {
        double factor = atom_getfloat(argv);
        if (factor >= 0.0 && factor < 1.0) {
            x->x_zero_padding_factor = factor;
            if (argc > 1) { // Optional alignment provided
                 x->x_win_align = atom_to_window_alignment(argv + 1);
            }
            if (x->analyzer) {
                x->analyzer->setZeroPadding(static_cast<float>(x->x_zero_padding_factor), x->x_win_align);
            }
        } else {
            object_error((t_object *)x, "zeropadding factor must be between 0.0 and < 1.0");
        }
    } else {
        object_error((t_object *)x, "zeropadding method requires a float factor [optional alignment]");
    }
}

void rmsoverlap_max_normalize(t_rmsoverlap_max *x, t_symbol *s, long argc, t_atom *argv) {
    if (argc > 0) {
        RMSAnalyzer::NormalizationType new_norm_type = atom_to_normalization_type(argv);
        double new_fixed_mult = x->x_fixed_norm_multiplier;

        if (new_norm_type == RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER) {
            if (argc > 1 && atom_gettype(argv + 1) == A_FLOAT) {
                new_fixed_mult = atom_getfloat(argv + 1);
            } else {
                object_error((t_object *)x, "'fixed' normalization requires a float multiplier argument");
                return; // Or default
            }
        }
        x->x_norm_type = new_norm_type;
        x->x_fixed_norm_multiplier = new_fixed_mult;
        if (x->analyzer) {
            x->analyzer->setNormalization(x->x_norm_type, static_cast<float>(x->x_fixed_norm_multiplier));
        }
    } else {
        object_error((t_object *)x, "normalize method requires arguments (type [value])");
    }
}

void rmsoverlap_max_get_window(t_rmsoverlap_max *x) {
    if (x->analyzer) {
        const std::vector<float>& win_func = x->analyzer->getWindowFunction();
        if (!win_func.empty()) {
            t_atom* atom_list = (t_atom*)sysmem_newptr(win_func.size() * sizeof(t_atom));
            if (atom_list) {
                for (size_t i = 0; i < win_func.size(); ++i) {
                    atom_setfloat(&atom_list[i], win_func[i]);
                }
                outlet_anything(x->m_outlet_list, gensym("window"), static_cast<short>(win_func.size()), atom_list);
                sysmem_freeptr(atom_list);
            } else {
                object_error((t_object *)x, "could not allocate memory for window list");
            }
        } else {
            outlet_anything(x->m_outlet_list, gensym("window"), 0, nullptr);
        }
    } else {
        object_error((t_object *)x, "analyzer not initialized, cannot get window");
    }
}

void rmsoverlap_max_get_window_sum(t_rmsoverlap_max *x) {
    if (x->analyzer) {
        const std::vector<float>& sum_vec = x->analyzer->getWindowOverlapSum();
         if (!sum_vec.empty()) {
            t_atom* atom_list = (t_atom*)sysmem_newptr(sum_vec.size() * sizeof(t_atom));
            if (atom_list) {
                for (size_t i = 0; i < sum_vec.size(); ++i) {
                    atom_setfloat(&atom_list[i], sum_vec[i]);
                }
                outlet_anything(x->m_outlet_list, gensym("window_sum"), static_cast<short>(sum_vec.size()), atom_list);
                sysmem_freeptr(atom_list);
            } else {
                object_error((t_object *)x, "could not allocate memory for window_sum list");
            }
        } else {
            outlet_anything(x->m_outlet_list, gensym("window_sum"), 0, nullptr);
        }
    } else {
        object_error((t_object *)x, "analyzer not initialized, cannot get window_sum");
    }
}

void rmsoverlap_max_get_norm_vals(t_rmsoverlap_max *x) {
    if (x->analyzer) {
        const std::vector<float>& norm_vals = x->analyzer->getNormalizationBuffer();
        if (!norm_vals.empty()) {
            t_atom* atom_list = (t_atom*)sysmem_newptr(norm_vals.size() * sizeof(t_atom));
            if (atom_list) {
                for (size_t i = 0; i < norm_vals.size(); ++i) {
                    atom_setfloat(&atom_list[i], norm_vals[i]);
                }
                outlet_anything(x->m_outlet_list, gensym("norm_factors"), static_cast<short>(norm_vals.size()), atom_list);
                sysmem_freeptr(atom_list);
            } else {
                object_error((t_object *)x, "could not allocate memory for norm_factors list");
            }
        } else {
            outlet_anything(x->m_outlet_list, gensym("norm_factors"), 0, nullptr);
        }
    } else {
        object_error((t_object *)x, "analyzer not initialized, cannot get norm_factors");
    }
}

// TODO:
// 1. Implement message handlers for all parameters (window size, hop size etc.)
//    similar to how `rmsoverlap_max_window` is started.
// 2. Ensure correct type conversions (Max uses double for audio, long for integers in messages).
// 3. Review memory management (sysmem_newptr/freeptr for atoms).
// 4. Create a CMakeLists.txt for building this Max external.
// 5. Test thoroughly in Max.
// 6. Add help file for Max.
// 7. Consider if direct float/int messages should set primary parameters like window_size/hop_size.
//    (e.g. receiving a float in the first inlet without a selector).
// 8. The perform routine currently allocates temporary buffers for float/double conversion
//    every call. This is inefficient. Explore options:
//    a. Make RMSAnalyzer templated on sample type (float/double).
//    b. Add a double-specific process method to RMSAnalyzer.
//    c. Pre-allocate these temp buffers in rmsoverlap_max_dsp64 and reuse. (Chosen for now)

// Modification for perform routine to pre-allocate buffers:
// Add to t_rmsoverlap_max struct:
//    std::vector<float> m_temp_input_buffer;
//    std::vector<float> m_temp_output_buffer;

// In rmsoverlap_max_dsp64:
//    x->m_temp_input_buffer.resize(maxvectorsize);
//    x->m_temp_output_buffer.resize(maxvectorsize);

// In rmsoverlap_max_perform64:
//    Use x->m_temp_input_buffer.data() and x->m_temp_output_buffer.data()
//    Ensure sizes are checked if maxvectorsize can change. (It usually doesn't without dspreinit)

