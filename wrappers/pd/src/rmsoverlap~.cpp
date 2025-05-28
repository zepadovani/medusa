#include "m_pd.h"
#include "rms_analyzer.h" // Include the C++ header
#include "windowing.h"    // Make sure Windowing enums are available
#include "../utils/include/pd_arg_parser.h" // Include the new argument parser
#include <string>
#include <vector> // Required for std::vector used in get_window

// Helper function to convert string to WindowType
static Windowing::Type string_to_window_type(const char* s) { // Changed to Windowing::Type
    std::string str = s;
    if (str == "rect" || str == "rectangular" || str == "0") return Windowing::Type::RECTANGULAR;
    if (str == "hann" || str == "hanning" || str == "1") return Windowing::Type::HANNING;
    if (str == "tri" || str == "triangular" || str == "2") return Windowing::Type::TRIANGULAR;
    if (str == "hamm" || str == "hamming" || str == "3") return Windowing::Type::HAMMING;
    if (str == "black" || str == "blackman" || str == "4") return Windowing::Type::BLACKMAN;
    if (str == "cos" || str == "cosine" || str == "5") return Windowing::Type::COSINE;
    return Windowing::Type::RECTANGULAR; // Default
}

// Helper function to convert string to WindowAlignment
static Windowing::Alignment string_to_window_alignment(const char* s) { // Changed to Windowing::Alignment
    std::string str = s;
    if (str == "l" || str == "left" || str == "0") return Windowing::Alignment::LEFT;
    if (str == "c" || str == "center" || str == "1") return Windowing::Alignment::CENTER;
    if (str == "r" || str == "right" || str == "2") return Windowing::Alignment::RIGHT;
    return Windowing::Alignment::LEFT; // Default
}

// Helper function to convert string to NormalizationType
static RMSAnalyzer::NormalizationType string_to_normalization_type(const char* s) {
    std::string str = s;
    if (str == "win_rms" || str == "0") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS;
    if (str == "win_mean" || str == "1") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_MEAN;
    if (str == "win_vals" || str == "2") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_VALS;
    if (str == "overlap_inverse" || str == "overlap" || str == "3") return RMSAnalyzer::NormalizationType::OVERLAP_INVERSE;
    if (str == "fixed") return RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER; 
    if (str == "none" || str == "5") return RMSAnalyzer::NormalizationType::NONE;
    return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS; // Default
}

// Define a C-style struct to hold the C++ object
typedef struct _rmsoverlap_tilde_cpp {
    t_object x_obj;
    t_float x_f; // Dummy float for Pure Data, signals come from inlets
    RMSAnalyzer* analyzer; // Pointer to the C++ RMSAnalyzer object
    t_outlet *x_out_rms;   // Outlet for RMS values
    t_outlet *x_list_out;  // Outlet for list messages

    // Stored parameters
    int x_window_size;
    int x_hop_size;
    Windowing::Type x_win_type; // Changed to Windowing::Type
    float x_zero_padding_factor;
    Windowing::Alignment x_win_align; // Changed to Windowing::Alignment
    RMSAnalyzer::NormalizationType x_norm_type;
    float x_fixed_norm_multiplier;

} t_rmsoverlap_tilde_cpp;

// Declare the class
static t_class *rmsoverlap_tilde_cpp_class;

// --- PD Method Implementations ---

// DSP processing function
static t_int *rmsoverlap_tilde_cpp_perform(t_int *w) {
    t_rmsoverlap_tilde_cpp *x = (t_rmsoverlap_tilde_cpp *)(w[1]);
    t_sample *in = (t_sample *)(w[2]);
    t_sample *out_rms = (t_sample *)(w[3]);
    int n = (int)(w[4]); // Block size

    if (x->analyzer) {
        x->analyzer->process(in, out_rms, n);
    } else {
        // Analyzer not initialized, output silence
        for(int i = 0; i < n; ++i) {
            out_rms[i] = 0;
        }
    }
    return (w + 5);
}

// Add object to DSP chain
static void rmsoverlap_tilde_cpp_dsp(t_rmsoverlap_tilde_cpp *x, t_signal **sp) {
    if (x->x_window_size <= 0 || x->x_hop_size <= 0) {
        pd_error(x, "rmsoverlap~: window size and hop size must be positive. DSP not started.");
        return;
    }
    if (x->analyzer) {
        delete x->analyzer;
    }
    // Create RMSAnalyzer with all stored parameters and current block size
    x->analyzer = new RMSAnalyzer(
        x->x_window_size,
        x->x_hop_size,
        x->x_win_type,
        x->x_zero_padding_factor,
        x->x_win_align,
        x->x_norm_type,
        x->x_fixed_norm_multiplier,
        sp[0]->s_n // block size from PD
    );

    dsp_add(rmsoverlap_tilde_cpp_perform, 4, x, sp[0]->s_vec, sp[1]->s_vec, sp[0]->s_n);
}

// Cleanup function when object is destroyed
static void rmsoverlap_tilde_cpp_free(t_rmsoverlap_tilde_cpp *x) {
    if (x->analyzer) {
        delete x->analyzer;
        x->analyzer = nullptr;
    }
    outlet_free(x->x_out_rms);
    outlet_free(x->x_list_out);
}

// Method for setting window type
static void rmsoverlap_tilde_cpp_window(t_rmsoverlap_tilde_cpp *x, t_symbol *s, int argc, t_atom *argv) {
    if (argc > 0 && argv[0].a_type == A_SYMBOL) {
        x->x_win_type = string_to_window_type(atom_getsymbol(&argv[0])->s_name);
        if (x->analyzer) {
            x->analyzer->setWindowType(x->x_win_type);
        }
    } else if (argc > 0 && argv[0].a_type == A_FLOAT) {
        char buf[7]; // "xxxxxx" + null
        snprintf(buf, sizeof(buf), "%f", atom_getfloat(&argv[0]));
        x->x_win_type = string_to_window_type(buf);
         if (x->analyzer) {
            x->analyzer->setWindowType(x->x_win_type);
        }
    } else {
        pd_error(x, "rmsoverlap~: window method requires a symbol or number argument (e.g., rect, hann, 0, 1)");
    }
}

// Method for setting window alignment
static void rmsoverlap_tilde_cpp_winalign(t_rmsoverlap_tilde_cpp *x, t_symbol *s, int argc, t_atom *argv) {
    if (argc > 0 && argv[0].a_type == A_SYMBOL) {
        x->x_win_align = string_to_window_alignment(atom_getsymbol(&argv[0])->s_name);
        if (x->analyzer) {
            x->analyzer->setZeroPadding(x->x_zero_padding_factor, x->x_win_align);
        }
    } else if (argc > 0 && argv[0].a_type == A_FLOAT) {
        char buf[7]; 
        snprintf(buf, sizeof(buf), "%f", atom_getfloat(&argv[0]));
        x->x_win_align = string_to_window_alignment(buf);
        if (x->analyzer) {
            x->analyzer->setZeroPadding(x->x_zero_padding_factor, x->x_win_align);
        }
    } else {
        pd_error(x, "rmsoverlap~: winalign method requires a symbol argument (e.g., left, center, right)");
    }
}

// Method for setting zero padding factor
static void rmsoverlap_tilde_cpp_zeropadding(t_rmsoverlap_tilde_cpp *x, t_symbol *s, int argc, t_atom *argv) {
    if (argc > 0 && argv[0].a_type == A_FLOAT) {
        float factor = atom_getfloat(&argv[0]);
        if (factor >= 0.0f && factor < 1.0f) { // Factor should be < 1.0
            x->x_zero_padding_factor = factor;
            if (x->analyzer) {
                x->analyzer->setZeroPadding(x->x_zero_padding_factor, x->x_win_align);
            }
        } else {
            pd_error(x, "rmsoverlap~: zeropadding factor must be between 0.0 and < 1.0");
        }
    } else {
        pd_error(x, "rmsoverlap~: zeropadding method requires a float argument (factor)");
    }
}

// Method for setting normalization type
static void rmsoverlap_tilde_cpp_normalize(t_rmsoverlap_tilde_cpp *x, t_symbol *s, int argc, t_atom *argv) {
    if (argc > 0) {
        pd_utils::ArgParser parser(argc, argv, (t_object*)x); // Use parser for method args too

        if (parser.has_flag("type")) { // Expecting @type <name>
            std::string norm_str = parser.get_string("type", "win_rms");
            x->x_norm_type = string_to_normalization_type(norm_str.c_str());
            
            if (x->x_norm_type == RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER) {
                x->x_fixed_norm_multiplier = parser.get_float("value", 1.0f); // Expecting @value <float>
            }
        } else if (argc == 1 && argv[0].a_type == A_SYMBOL) { // Legacy: normalize <name>
             const char* norm_str_legacy = atom_getsymbol(&argv[0])->s_name;
             x->x_norm_type = string_to_normalization_type(norm_str_legacy);
             if (x->x_norm_type == RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER) {
                 pd_error(x, "rmsoverlap~: 'fixed' normalization type via method requires a subsequent float argument or use @type fixed @value <float>.");
                 x->x_fixed_norm_multiplier = 1.0f; // Default if no value provided
             }
        } else if (argc == 2 && argv[0].a_type == A_SYMBOL && std::string(atom_getsymbol(&argv[0])->s_name) == "fixed" && argv[1].a_type == A_FLOAT) { // Legacy: normalize fixed <value>
            x->x_norm_type = RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER;
            x->x_fixed_norm_multiplier = atom_getfloat(&argv[1]);
        }
         else if (argc == 1 && argv[0].a_type == A_FLOAT) { // Legacy: normalize <value> (implies fixed)
            x->x_norm_type = RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER;
            x->x_fixed_norm_multiplier = atom_getfloat(&argv[0]);
        }
        else {
             pd_error(x, "rmsoverlap~: normalize method usage: normalize @type <name> [@value <float_if_fixed>], or normalize <name> [<value_if_fixed>]");
             return;
        }

        if (x->analyzer) {
            x->analyzer->setNormalization(x->x_norm_type, x->x_fixed_norm_multiplier);
        }
        post("rmsoverlap~: Normalization set to %d, fixed_val %.2f", static_cast<int>(x->x_norm_type), x->x_fixed_norm_multiplier);

    } else {
        post("rmsoverlap~: Current normalization: type=%d, fixed_val=%.2f", static_cast<int>(x->x_norm_type), x->x_fixed_norm_multiplier);
    }
}

// Method to get window function
static void rmsoverlap_tilde_cpp_get_window(t_rmsoverlap_tilde_cpp *x) {
    if (x->analyzer) {
        const std::vector<float>& win_func = x->analyzer->getWindowFunction();
        if (!win_func.empty()) {
            t_atom* atom_list = (t_atom*)getbytes(win_func.size() * sizeof(t_atom));
            if (atom_list) {
                for (size_t i = 0; i < win_func.size(); ++i) {
                    SETFLOAT(&atom_list[i], win_func[i]);
                }
                outlet_list(x->x_list_out, &s_list, static_cast<int>(win_func.size()), atom_list);
                freebytes(atom_list, win_func.size() * sizeof(t_atom));
            } else {
                pd_error(x, "rmsoverlap~: could not allocate memory for window list");
            }
        } else {
             outlet_anything(x->x_list_out, gensym("window"), 0, NULL); // Send empty list with "window" selector
        }
    } else {
        pd_error(x, "rmsoverlap~: analyzer not initialized, cannot get window");
    }
}

// Method to get window overlap sum (for normalization type 2 debugging)
static void rmsoverlap_tilde_cpp_get_window_sum(t_rmsoverlap_tilde_cpp *x) {
    if (x->analyzer) {
        const std::vector<float>& sum_vec = x->analyzer->getWindowOverlapSum();
        if (!sum_vec.empty()) {
            t_atom* atom_list = (t_atom*)getbytes(sum_vec.size() * sizeof(t_atom));
            if (atom_list) {
                for (size_t i = 0; i < sum_vec.size(); ++i) {
                    SETFLOAT(&atom_list[i], sum_vec[i]);
                }
                outlet_list(x->x_list_out, gensym("window_sum"), static_cast<int>(sum_vec.size()), atom_list);
                freebytes(atom_list, sum_vec.size() * sizeof(t_atom));
            } else {
                pd_error(x, "rmsoverlap~: could not allocate memory for window_sum list");
            }
        } else {
             outlet_anything(x->x_list_out, gensym("window_sum"), 0, NULL);
        }
    } else {
        pd_error(x, "rmsoverlap~: analyzer not initialized, cannot get window_sum");
    }
}

// Method to get normalization values (factors applied to output)
static void rmsoverlap_tilde_cpp_get_norm_vals(t_rmsoverlap_tilde_cpp *x) {
    if (x->analyzer) {
        const std::vector<float>& norm_vals = x->analyzer->getNormalizationBuffer();
        if (!norm_vals.empty()) {
            t_atom* atom_list = (t_atom*)getbytes(norm_vals.size() * sizeof(t_atom));
            if (atom_list) {
                for (size_t i = 0; i < norm_vals.size(); ++i) {
                    SETFLOAT(&atom_list[i], norm_vals[i]);
                }
                // Use a different selector for clarity, e.g., "norm_factors"
                outlet_list(x->x_list_out, gensym("norm_factors"), static_cast<int>(norm_vals.size()), atom_list);
                freebytes(atom_list, norm_vals.size() * sizeof(t_atom));
            } else {
                pd_error(x, "rmsoverlap~: could not allocate memory for norm_factors list");
            }
        } else {
            outlet_anything(x->x_list_out, gensym("norm_factors"), 0, NULL);
        }
    } else {
        pd_error(x, "rmsoverlap~: analyzer not initialized, cannot get norm_factors");
    }
}

// Method to dump current parameters
static void rmsoverlap_tilde_cpp_dump(t_rmsoverlap_tilde_cpp *x) {
    t_atom PDBuffer[7]; // For 7 parameters
    SETSYMBOL(&PDBuffer[0], gensym("winsize"));
    SETFLOAT(&PDBuffer[1], x->x_window_size);
    outlet_list(x->x_list_out, &s_list, 2, PDBuffer);

    SETSYMBOL(&PDBuffer[0], gensym("hopsize"));
    SETFLOAT(&PDBuffer[1], x->x_hop_size);
    outlet_list(x->x_list_out, &s_list, 2, PDBuffer);

    SETSYMBOL(&PDBuffer[0], gensym("window"));
    SETSYMBOL(&PDBuffer[1], gensym(Windowing::toString(x->x_win_type).c_str())); // Assuming Windowing::toString exists
    outlet_list(x->x_list_out, &s_list, 2, PDBuffer);
    
    SETSYMBOL(&PDBuffer[0], gensym("zeropad"));
    SETFLOAT(&PDBuffer[1], x->x_zero_padding_factor);
    outlet_list(x->x_list_out, &s_list, 2, PDBuffer);

    SETSYMBOL(&PDBuffer[0], gensym("winalign"));
    SETSYMBOL(&PDBuffer[1], gensym(Windowing::toString(x->x_win_align).c_str())); // Assuming Windowing::toString exists
    outlet_list(x->x_list_out, &s_list, 2, PDBuffer);

    SETSYMBOL(&PDBuffer[0], gensym("normtype"));
    SETSYMBOL(&PDBuffer[1], gensym(RMSAnalyzer::toString(x->x_norm_type).c_str())); // Assuming RMSAnalyzer::toString exists
    outlet_list(x->x_list_out, &s_list, 2, PDBuffer);

    if (x->x_norm_type == RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER) {
        SETSYMBOL(&PDBuffer[0], gensym("normval"));
        SETFLOAT(&PDBuffer[1], x->x_fixed_norm_multiplier);
        outlet_list(x->x_list_out, &s_list, 2, PDBuffer);
    }
}

// Constructor function
static void *rmsoverlap_tilde_cpp_new(t_symbol *s, int argc, t_atom *argv) {
    t_rmsoverlap_tilde_cpp *x = (t_rmsoverlap_tilde_cpp *)pd_new(rmsoverlap_tilde_cpp_class);
    if (!x) {
        pd_error(nullptr, "rmsoverlap~: Failed to create object.");
        return nullptr;
    }

    // Initialize with default values
    x->analyzer = nullptr;
    x->x_window_size = 1024;
    x->x_hop_size = 512;
    x->x_win_type = Windowing::Type::HANNING;
    x->x_zero_padding_factor = 0.0f;
    x->x_win_align = Windowing::Alignment::CENTER;
    x->x_norm_type = RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS;
    x->x_fixed_norm_multiplier = 1.0f;

    // Use the ArgParser
    pd_utils::ArgParser parser(argc, argv, (t_object*)x);

    // --- Parse Creation Arguments ---
    // @winsize <int>
    x->x_window_size = static_cast<int>(parser.get_float("winsize", static_cast<float>(x->x_window_size)));
    if (x->x_window_size <= 0) {
        pd_error(x, "rmsoverlap~: @winsize must be > 0. Using default %d", 1024);
        x->x_window_size = 1024;
    }

    // @hopsize <int>
    x->x_hop_size = static_cast<int>(parser.get_float("hopsize", static_cast<float>(x->x_hop_size)));
    if (x->x_hop_size <= 0) {
        pd_error(x, "rmsoverlap~: @hopsize must be > 0. Using default %d", 512);
        x->x_hop_size = 512;
    }
    
    // @window <symbol|int>
    if (parser.has_flag("window")) {
        std::string win_str = parser.get_string("window", "hanning");
        x->x_win_type = string_to_window_type(win_str.c_str());
    }

    // @zeropad <float>
    x->x_zero_padding_factor = parser.get_float("zeropad", x->x_zero_padding_factor);
    if (x->x_zero_padding_factor < 0.0f || x->x_zero_padding_factor >= 1.0f) {
        pd_error(x, "rmsoverlap~: @zeropad must be 0.0 <= factor < 1.0. Using default %.2f", 0.0f);
        x->x_zero_padding_factor = 0.0f;
    }

    // @winalign <symbol|int>
    if (parser.has_flag("winalign")) {
        std::string align_str = parser.get_string("winalign", "center");
        x->x_win_align = string_to_window_alignment(align_str.c_str());
    }

    // @norm <symbol|int> [float_if_fixed]
    if (parser.has_flag("norm")) {
        std::string norm_str = parser.get_string("norm", "win_rms");
        x->x_norm_type = string_to_normalization_type(norm_str.c_str());
        if (x->x_norm_type == RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER) {
            x->x_fixed_norm_multiplier = parser.get_float("normval", 1.0f);
        }
    }

    // Create outlets
    x->x_out_rms = outlet_new(&x->x_obj, &s_signal);
    x->x_list_out = outlet_new(&x->x_obj, &s_list); // For parameter dumps or other info

    post("rmsoverlap~: Initialized with win_size=%d, hop_size=%d, win_type=%d, zero_pad=%.2f, win_align=%d, norm_type=%d, norm_fixed_val=%.2f",
         x->x_window_size, x->x_hop_size, static_cast<int>(x->x_win_type), x->x_zero_padding_factor,
         static_cast<int>(x->x_win_align), static_cast<int>(x->x_norm_type), x->x_fixed_norm_multiplier);

    return (void *)x;
}

// --- Setup function for PD ---
extern "C" {
    void rmsoverlap_tilde_setup(void) {
        rmsoverlap_tilde_cpp_class = class_new(gensym("rmsoverlap~"),
                                           (t_newmethod)rmsoverlap_tilde_cpp_new,
                                           (t_method)rmsoverlap_tilde_cpp_free,
                                           sizeof(t_rmsoverlap_tilde_cpp),
                                           CLASS_DEFAULT,
                                           A_GIMME, // Arguments
                                           0);

        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_dsp, gensym("dsp"), A_CANT, 0);
        CLASS_MAINSIGNALIN(rmsoverlap_tilde_cpp_class, t_rmsoverlap_tilde_cpp, x_f);

        // Add methods for parameters
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_window, gensym("window"), A_GIMME, 0);
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_winalign, gensym("winalign"), A_GIMME, 0);
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_zeropadding, gensym("zeropadding"), A_GIMME, 0);
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_normalize, gensym("normalize"), A_GIMME, 0);
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_dump, gensym("dump"), A_NULL, 0);
        
        // Add method for getting window
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_get_window, gensym("get_window"), A_NULL, 0);
        // Add new methods for getting window sum and norm factors
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_get_window_sum, gensym("get_window_sum"), A_NULL, 0);
        class_addmethod(rmsoverlap_tilde_cpp_class, (t_method)rmsoverlap_tilde_cpp_get_norm_vals, gensym("get_norm_vals"), A_NULL, 0);

        post("rmsoverlap~: C++ RMS Overlap Analyzer v0.2 (pd_arg_parser enabled)");
        post("rmsoverlap~ Usage: [rmsoverlap~ @winsize <int> @hopsize <int> @window <name> @zeropad <f> @winalign <name> @norm <name> [@normval <f>]]");
    }
}
