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
    
    // Parameters stored in the Max object
    long x_window_size;
    long x_hop_size;
    Windowing::Type x_win_type;         // Actual enum storage
    t_symbol *s_win_type_attr;          // For attribute system to store the symbol from @wintype
    double x_zero_padding_factor;
    Windowing::Alignment x_win_align;   // Actual enum storage
    t_symbol *s_winalign_attr;          // For attribute system from @winalign
    RMSAnalyzer::NormalizationType x_norm_type; // Actual enum storage
    t_symbol *s_normtype_attr;          // For attribute system from @normtype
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

// Attribute setter prototypes
t_max_err rmsoverlap_max_attr_set_winsize(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv);
t_max_err rmsoverlap_max_attr_set_hopsize(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv);
t_max_err rmsoverlap_max_attr_set_wintype(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv);
t_max_err rmsoverlap_max_attr_set_zeropad(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv);
t_max_err rmsoverlap_max_attr_set_winalign(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv);
t_max_err rmsoverlap_max_attr_set_normtype(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv);
t_max_err rmsoverlap_max_attr_set_normfixedval(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv);

// Dump method
void rmsoverlap_max_dump(t_rmsoverlap_max *x);

// Custom message methods (prototypes)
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
    class_addmethod(c, (method)rmsoverlap_max_dump, "dump", 0); // Add dump method
    
    // Custom messages for getting data (setters are now attributes)
    class_addmethod(c, (method)rmsoverlap_max_get_window, "get_window", 0);
    class_addmethod(c, (method)rmsoverlap_max_get_window_sum, "get_window_sum", 0);
    class_addmethod(c, (method)rmsoverlap_max_get_norm_vals, "get_norm_vals", 0);

    // Attributes
    CLASS_ATTR_LONG(c, "winsize", 0, t_rmsoverlap_max, x_window_size);
    CLASS_ATTR_ACCESSORS(c, "winsize", NULL, (method)rmsoverlap_max_attr_set_winsize);
    CLASS_ATTR_LABEL(c, "winsize", 0, "Window Size (samples)");
    CLASS_ATTR_SAVE(c, "winsize", 1); // Make attribute saveable with the patcher

    CLASS_ATTR_LONG(c, "hopsize", 0, t_rmsoverlap_max, x_hop_size);
    CLASS_ATTR_ACCESSORS(c, "hopsize", NULL, (method)rmsoverlap_max_attr_set_hopsize);
    CLASS_ATTR_LABEL(c, "hopsize", 0, "Hop Size (samples)");
    CLASS_ATTR_SAVE(c, "hopsize", 1);

    CLASS_ATTR_SYM(c, "wintype", 0, t_rmsoverlap_max, s_win_type_attr);
    CLASS_ATTR_ACCESSORS(c, "wintype", NULL, (method)rmsoverlap_max_attr_set_wintype);
    CLASS_ATTR_LABEL(c, "wintype", 0, "Window Type (symbol: rect, hann, etc.)");
    CLASS_ATTR_SAVE(c, "wintype", 1);
    
    CLASS_ATTR_FLOAT(c, "zeropad", 0, t_rmsoverlap_max, x_zero_padding_factor); // Max uses double for A_FLOAT, stored as double
    CLASS_ATTR_ACCESSORS(c, "zeropad", NULL, (method)rmsoverlap_max_attr_set_zeropad);
    CLASS_ATTR_LABEL(c, "zeropad", 0, "Zero Padding Factor (0.0 to <1.0)");
    CLASS_ATTR_SAVE(c, "zeropad", 1);

    CLASS_ATTR_SYM(c, "winalign", 0, t_rmsoverlap_max, s_winalign_attr);
    CLASS_ATTR_ACCESSORS(c, "winalign", NULL, (method)rmsoverlap_max_attr_set_winalign);
    CLASS_ATTR_LABEL(c, "winalign", 0, "Window Alignment (symbol: left, center, right)");
    CLASS_ATTR_SAVE(c, "winalign", 1);

    CLASS_ATTR_SYM(c, "normtype", 0, t_rmsoverlap_max, s_normtype_attr);
    CLASS_ATTR_ACCESSORS(c, "normtype", NULL, (method)rmsoverlap_max_attr_set_normtype);
    CLASS_ATTR_LABEL(c, "normtype", 0, "Normalization Type (symbol: win_rms, none, etc.)");
    CLASS_ATTR_SAVE(c, "normtype", 1);
    
    CLASS_ATTR_FLOAT(c, "normfixedval", 0, t_rmsoverlap_max, x_fixed_norm_multiplier);
    CLASS_ATTR_ACCESSORS(c, "normfixedval", NULL, (method)rmsoverlap_max_attr_set_normfixedval);
    CLASS_ATTR_LABEL(c, "normfixedval", 0, "Fixed Normalization Multiplier (if normtype is 'fixed')");
    CLASS_ATTR_SAVE(c, "normfixedval", 1);

    class_dspinit(c); // Initialize class for MSP
    class_register(CLASS_BOX, c);
    s_rmsoverlap_max_class = c;

    post("rmsoverlap~ (C++ Max wrapper) loaded");
}

void *rmsoverlap_max_new(t_symbol *s, long argc, t_atom *argv) {
    t_rmsoverlap_max *x = (t_rmsoverlap_max *)object_alloc(s_rmsoverlap_max_class);

    if (x) {
        dsp_setup((t_pxobject *)x, 1); // 1 signal inlet

        // Initialize parameters to defaults FIRST
        x->x_window_size = 1024;
        x->x_hop_size = 512;
        x->x_win_type = Windowing::Type::RECTANGULAR; // Default enum value
        x->s_win_type_attr = gensym("rectangular");   // Default symbol for attribute
        x->x_zero_padding_factor = 0.0;
        x->x_win_align = Windowing::Alignment::LEFT;  // Default enum value
        x->s_winalign_attr = gensym("left");          // Default symbol for attribute
        x->x_norm_type = RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS; // Default enum value
        x->s_normtype_attr = gensym("win_rms");       // Default symbol for attribute
        x->x_fixed_norm_multiplier = 1.0;
        x->analyzer = nullptr;

        // Process attribute arguments (@name value) passed during instantiation
        attr_args_process(x, argc, argv);

        // Validate parameters (especially those not directly validated by setters, or for interdependencies)
        if (x->x_window_size <= 0) {
            object_warn((t_object *)x, "Invalid window_size %ld from attribute, defaulting to 1024", x->x_window_size);
            x->x_window_size = 1024;
        }
        if (x->x_hop_size <= 0) {
            object_warn((t_object *)x, "Invalid hop_size %ld from attribute, defaulting to 512", x->x_hop_size);
            x->x_hop_size = 512;
        }
        if (x->x_hop_size > x->x_window_size) {
            object_warn((t_object *)x, "hop_size %ld > window_size %ld from attributes, adjusting hop_size to %ld", x->x_hop_size, x->x_window_size, x->x_window_size);
            x->x_hop_size = x->x_window_size; 
        }
        if (x->x_zero_padding_factor < 0.0) {
             object_warn((t_object *)x, "Invalid zeropad %f from attribute, defaulting to 0.0", x->x_zero_padding_factor);
            x->x_zero_padding_factor = 0.0;
        }
        if (x->x_zero_padding_factor >= 1.0) {
            object_warn((t_object *)x, "Invalid zeropad %f from attribute (>=1.0), defaulting to 0.999", x->x_zero_padding_factor);
            x->x_zero_padding_factor = 0.999; 
        }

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

    // Resize temp buffers for perform routine
    try {
        x->m_temp_input_buffer.resize(maxvectorsize);
        x->m_temp_output_buffer.resize(maxvectorsize);
    } catch (const std::bad_alloc& e) {
        object_error((t_object*)x, "Failed to allocate temporary buffers for audio processing: %s", e.what());
        return; 
    }

    object_method(dsp64, gensym("dsp_add64"), x, rmsoverlap_max_perform64, 0, NULL);
}

void rmsoverlap_max_perform64(t_rmsoverlap_max *x, t_object *dsp64, double **ins, long numins, double **outs, long numouts, long sampleframes, long flags, void *userparam) {
    if (!x->analyzer || numins < 1 || numouts < 1) {
        double *out = outs[0];
        for (long i = 0; i < sampleframes; ++i) {
            out[i] = 0.0;
        }
        return;
    }

    double *in_signal = ins[0];
    double *out_signal = outs[0];
    long n = sampleframes;

    if (x->m_temp_input_buffer.size() < n || x->m_temp_output_buffer.size() < n) {
        object_error((t_object*)x, "Temporary audio buffers undersized in perform routine.");
        for (long i = 0; i < n; ++i) {
            out_signal[i] = 0.0;
        }
        return;
    }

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

// --- Attribute Setters ---
t_max_err rmsoverlap_max_attr_set_winsize(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv) {
    if (argc > 0 && atom_gettype(argv) == A_LONG) {
        long new_size = atom_getlong(argv);
        if (new_size > 0) {
            bool hop_adjusted = false;
            if (new_size < x->x_hop_size) {
                 object_warn((t_object *)x, "@winsize (%ld) is smaller than current @hopsize (%ld). Adjusting @hopsize to %ld.", new_size, x->x_hop_size, new_size);
                 x->x_hop_size = new_size;
                 hop_adjusted = true;
            }
            x->x_window_size = new_size;

            if (x->analyzer) {
                x->analyzer->setWindowSize(static_cast<int>(x->x_window_size));
                if (hop_adjusted) {
                    x->analyzer->setHopSize(static_cast<int>(x->x_hop_size));
                }
            }
        } else {
            object_error((t_object *)x, "@winsize must be positive. Value %ld ignored.", new_size);
            return MAX_ERR_GENERIC;
        }
    } else {
        object_error((t_object *)x, "@winsize attribute requires a long argument.");
        return MAX_ERR_GENERIC;
    }
    return MAX_ERR_NONE;
}

t_max_err rmsoverlap_max_attr_set_hopsize(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv) {
    if (argc > 0 && atom_gettype(argv) == A_LONG) {
        long new_hop = atom_getlong(argv);
        if (new_hop > 0) {
            if (new_hop > x->x_window_size) {
                 object_warn((t_object *)x, "@hopsize (%ld) is larger than @winsize (%ld). Analyzer may clamp or behave unexpectedly. Consider increasing @winsize.", new_hop, x->x_window_size);
            }
            x->x_hop_size = new_hop;

            if (x->analyzer) {
                x->analyzer->setHopSize(static_cast<int>(x->x_hop_size));
            }
        } else {
            object_error((t_object *)x, "@hopsize must be positive. Value %ld ignored.", new_hop);
            return MAX_ERR_GENERIC;
        }
    } else {
        object_error((t_object *)x, "@hopsize attribute requires a long argument.");
        return MAX_ERR_GENERIC;
    }
    return MAX_ERR_NONE;
}

t_max_err rmsoverlap_max_attr_set_wintype(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv) {
    if (argc > 0 && (atom_gettype(argv) == A_SYM || atom_gettype(argv) == A_LONG)) {
        Windowing::Type new_type = atom_to_window_type(argv);
        x->x_win_type = new_type;

        std::string type_str_std = Windowing::toString(new_type);
        if (type_str_std != "Unknown") {
            x->s_win_type_attr = gensym(type_str_std.c_str());
        } else {
            if (x->x_win_type == Windowing::Type::RECTANGULAR) x->s_win_type_attr = gensym("rectangular");
        }
        
        if (x->analyzer) {
            x->analyzer->setWindowType(x->x_win_type);
        }
    } else {
        object_error((t_object *)x, "@wintype attribute requires a symbol or integer argument.");
        return MAX_ERR_GENERIC; 
    }
    return MAX_ERR_NONE; 
}

t_max_err rmsoverlap_max_attr_set_winalign(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv) {
    if (argc > 0 && (atom_gettype(argv) == A_SYM || atom_gettype(argv) == A_LONG)) {
        Windowing::Alignment new_align = atom_to_window_alignment(argv);
        x->x_win_align = new_align;

        std::string align_str_std = Windowing::toString(new_align);
        if (align_str_std != "Unknown") {
            x->s_winalign_attr = gensym(align_str_std.c_str());
        } else {
            if (x->x_win_align == Windowing::Alignment::LEFT) x->s_winalign_attr = gensym("left");
        }

        if (x->analyzer) {
            x->analyzer->setZeroPadding(static_cast<float>(x->x_zero_padding_factor), x->x_win_align);
        }
    } else {
        object_error((t_object *)x, "@winalign attribute requires a symbol or integer argument.");
        return MAX_ERR_GENERIC;
    }
    return MAX_ERR_NONE;
}

t_max_err rmsoverlap_max_attr_set_zeropad(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv) {
    if (argc > 0 && atom_gettype(argv) == A_FLOAT) {
        double factor = atom_getfloat(argv);
        if (factor >= 0.0 && factor < 1.0) {
            x->x_zero_padding_factor = factor;
            if (x->analyzer) {
                x->analyzer->setZeroPadding(static_cast<float>(x->x_zero_padding_factor), x->x_win_align);
            }
        } else {
            object_error((t_object *)x, "@zeropad factor must be between 0.0 and < 1.0. Value %f ignored.", factor);
            return MAX_ERR_GENERIC;
        }
    } else {
        object_error((t_object *)x, "@zeropad attribute requires a float factor.");
        return MAX_ERR_GENERIC;
    }
    return MAX_ERR_NONE;
}

t_max_err rmsoverlap_max_attr_set_normtype(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv) {
    if (argc > 0 && (atom_gettype(argv) == A_SYM || atom_gettype(argv) == A_LONG)) {
        RMSAnalyzer::NormalizationType new_norm = atom_to_normalization_type(argv);
        x->x_norm_type = new_norm;

        std::string norm_str_std = RMSAnalyzer::toString(new_norm);
        if (norm_str_std != "Unknown") { 
            x->s_normtype_attr = gensym(norm_str_std.c_str());
        } else {
            if (x->x_norm_type == RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS) x->s_normtype_attr = gensym("win_rms");
        }

        if (x->analyzer) {
            x->analyzer->setNormalization(x->x_norm_type, static_cast<float>(x->x_fixed_norm_multiplier));
        }
    } else {
        object_error((t_object *)x, "@normtype attribute requires a symbol or integer argument.");
        return MAX_ERR_GENERIC;
    }
    return MAX_ERR_NONE;
}

t_max_err rmsoverlap_max_attr_set_normfixedval(t_rmsoverlap_max *x, void *attr, long argc, t_atom *argv) {
    if (argc > 0 && atom_gettype(argv) == A_FLOAT) {
        double val = atom_getfloat(argv);
        x->x_fixed_norm_multiplier = val;
        if (x->analyzer && x->x_norm_type == RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER) {
            x->analyzer->setNormalization(x->x_norm_type, static_cast<float>(x->x_fixed_norm_multiplier));
        }
    } else {
        object_error((t_object *)x, "@normfixedval attribute requires a float argument.");
        return MAX_ERR_GENERIC;
    }
    return MAX_ERR_NONE;
}

// --- Dump Method ---
void rmsoverlap_max_dump(t_rmsoverlap_max *x) {
    object_post((t_object *)x, "--- rmsoverlap~ Parameters (Attributes) ---");
    object_post((t_object *)x, "  Window Size (@winsize): %ld", x->x_window_size);
    object_post((t_object *)x, "  Hop Size (@hopsize): %ld", x->x_hop_size);
    object_post((t_object *)x, "  Window Type (@wintype): %s (enum val: %d, symbol: %s)",
                Windowing::toString(x->x_win_type).c_str(), static_cast<int>(x->x_win_type), x->s_win_type_attr->s_name);
    object_post((t_object *)x, "  Zero Padding Factor (@zeropad): %.6f", x->x_zero_padding_factor);
    object_post((t_object *)x, "  Window Alignment (@winalign): %s (enum val: %d, symbol: %s)",
                Windowing::toString(x->x_win_align).c_str(), static_cast<int>(x->x_win_align), x->s_winalign_attr->s_name);
    object_post((t_object *)x, "  Normalization Type (@normtype): %s (enum val: %d, symbol: %s)",
                RMSAnalyzer::toString(x->x_norm_type).c_str(), static_cast<int>(x->x_norm_type), x->s_normtype_attr->s_name);
    object_post((t_object *)x, "  Fixed Norm Multiplier (@normfixedval): %.6f", x->x_fixed_norm_multiplier);
    
    if (x->analyzer) {
        object_post((t_object*)x, "  Analyzer State: Initialized");
        object_post((t_object*)x, "    Actual Window Size (core): %d", x->analyzer->getWindowSize());
        object_post((t_object*)x, "    Actual Hop Size (core): %d", x->analyzer->getHopSize());
    } else {
        object_post((t_object*)x, "  Analyzer State: Not Initialized");
    }
    object_post((t_object *)x, "------------------------------------");
}

