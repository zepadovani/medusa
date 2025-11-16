#include <m_pd.h>        // Pure Data header
#include <cstring>       // For std::memcpy and std::memset
#include <string>        // For std::string
#include <vector>        // For intermediate storage if needed
#include <stdexcept>     // For standard exceptions (used in catch blocks)
#include <torch/torch.h> // LibTorch header

// Global variable for the class pointer
static t_class *pdtorchfft_class;

// Structure definition for the object's data space
typedef struct _pdtorchfft_tilde
{
    t_object x_obj; // Pd object management header
    t_sample x_f;   // Dummy for CLASS_MAINSIGNALIN

    torch::Device device; // Stores the chosen compute device (CPU or CUDA)
    int block_size;       // Pd's signal block size (vectorsize)

    t_outlet *real_out; // Outlet for the real part of the spectrum
    t_outlet *imag_out; // Outlet for the imaginary part of the spectrum

} t_pdtorchfft_tilde;

//------------------------------------------------------------------------------
// DSP Perform Routine (Unchanged)
//------------------------------------------------------------------------------
static t_int *PerformRoutineTorch(t_int *w)
{
    // Get arguments passed by dsp_add
    t_pdtorchfft_tilde *x = (t_pdtorchfft_tilde *)(w[1]);
    t_sample *in_buf = (t_sample *)(w[2]);
    t_sample *real_out_buf = (t_sample *)(w[3]);
    t_sample *imag_out_buf = (t_sample *)(w[4]);
    int n = (int)(w[5]);

    if (n <= 0) {
        std::memset(real_out_buf, 0, n * sizeof(t_sample));
        std::memset(imag_out_buf, 0, n * sizeof(t_sample));
        return (w + 6);
    }

    try {
        auto options = torch::TensorOptions().dtype(torch::kFloat32).device(torch::kCPU);
        torch::Tensor input_tensor = torch::from_blob(in_buf, {n}, options);
        torch::Tensor device_input_tensor = input_tensor.clone().to(x->device, torch::kFloat32, false);
        torch::Tensor spectrum = torch::fft::rfft(device_input_tensor);
        torch::Tensor spectrum_cpu = spectrum.cpu();
        torch::Tensor real_part = torch::real(spectrum_cpu).contiguous();
        torch::Tensor imag_part = torch::imag(spectrum_cpu).contiguous();
        const float *real_ptr = real_part.data_ptr<float>();
        const float *imag_ptr = imag_part.data_ptr<float>();
        int output_size = n / 2 + 1;

        std::memset(real_out_buf, 0, n * sizeof(t_sample));
        std::memset(imag_out_buf, 0, n * sizeof(t_sample));

        if (output_size <= n) {
            std::memcpy(real_out_buf, real_ptr, output_size * sizeof(float));
            std::memcpy(imag_out_buf, imag_ptr, output_size * sizeof(float));
        } else {
            pd_error(x, "pdtorch.fft~: Internal error: output size %d exceeds block size %d", output_size, n);
            std::memcpy(real_out_buf, real_ptr, n * sizeof(float));
            std::memcpy(imag_out_buf, imag_ptr, n * sizeof(float));
        }
    } catch (const c10::Error &e) {
        pd_error(x, "pdtorch.fft~: LibTorch error in DSP routine: %s", e.what());
        std::memset(real_out_buf, 0, n * sizeof(t_sample));
        std::memset(imag_out_buf, 0, n * sizeof(t_sample));
    } catch (const std::exception &e) {
        pd_error(x, "pdtorch.fft~: Standard error in DSP routine: %s", e.what());
        std::memset(real_out_buf, 0, n * sizeof(t_sample));
        std::memset(imag_out_buf, 0, n * sizeof(t_sample));
    } catch (...) {
        pd_error(x, "pdtorch.fft~: An unknown error occurred in DSP routine");
        std::memset(real_out_buf, 0, n * sizeof(t_sample));
        std::memset(imag_out_buf, 0, n * sizeof(t_sample));
    }

    return (w + 6);
}

//------------------------------------------------------------------------------
// DSP Add Method (Unchanged)
//------------------------------------------------------------------------------
static void AddDsp(t_pdtorchfft_tilde *x, t_signal **sp)
{
     if (x->block_size != sp[0]->s_n) {
        x->block_size = sp[0]->s_n;
         post("pdtorch.fft~: Block size set to %d", x->block_size);
    }
    dsp_add(PerformRoutineTorch, 5, x, sp[0]->s_vec, sp[1]->s_vec, sp[2]->s_vec, (t_int)sp[0]->s_n);
}


//------------------------------------------------------------------------------
// Constructor (MODIFIED for -cuda flag)
//------------------------------------------------------------------------------
static void *FFTNew(t_symbol *s, int argc, t_atom *argv) // s is ignored here with A_GIMME
{
    t_pdtorchfft_tilde *x = (t_pdtorchfft_tilde *)pd_new(pdtorchfft_class);
    if (!x) {
        pd_error(nullptr, "pdtorch.fft~: Failed to allocate memory for object.");
        return NULL;
    }

    // --- Default Settings ---
    x->device = torch::kCPU;           // Default device
    std::string device_arg_str = "cpu"; // Store the string derived from arguments

    // --- Parse Arguments (A_GIMME style) ---
    int current_argc = argc; // Use copies to iterate
    t_atom *current_argv = argv;

    while (current_argc > 0)
    {
        // Check if the current atom is a symbol (potential flag)
        if (current_argv->a_type == A_SYMBOL)
        {
            t_symbol *current_sym = atom_getsymbol(current_argv);
            const char* sym_name = current_sym->s_name;

            // Check for '-device' or '-d' flag (expects a value)
            if (strcmp(sym_name, "-device") == 0 || strcmp(sym_name, "-d") == 0)
            {
                // Check if there is a value *after* the flag
                if (current_argc >= 2 && (current_argv + 1)->a_type == A_SYMBOL)
                {
                    // Get the device name string
                    device_arg_str = atom_getsymbol(current_argv + 1)->s_name;
                    post("pdtorch.fft~: Found flag %s with value: %s", sym_name, device_arg_str.c_str());

                    // Consume both the flag and its value
                    current_argc -= 2;
                    current_argv += 2;
                }
                else
                {
                    // Error: flag found but no valid symbol value follows
                    pd_error(x, "pdtorch.fft~: Error: %s flag requires a symbol argument (e.g., cpu or cuda)", sym_name);
                    // Consume only the flag to avoid getting stuck
                    current_argc -= 1;
                    current_argv += 1;
                    // Keep previous/default device setting
                }
            }
            // Check for '-cuda' standalone flag
            else if (strcmp(sym_name, "-cuda") == 0)
            {
                device_arg_str = "cuda"; // Set device to cuda directly
                post("pdtorch.fft~: Found flag %s, setting device to CUDA.", sym_name);

                // Consume only the flag
                current_argc -= 1;
                current_argv += 1;
            }
            // Check for '-cpu' standalone flag (less common, but for consistency)
            else if (strcmp(sym_name, "-cpu") == 0)
            {
                 device_arg_str = "cpu"; // Set device to cpu directly
                 post("pdtorch.fft~: Found flag %s, setting device to CPU.", sym_name);

                 // Consume only the flag
                 current_argc -= 1;
                 current_argv += 1;
            }
            else // Unrecognized symbol argument
            {
                pd_error(x, "pdtorch.fft~: Warning: Ignoring unrecognized argument: %s", sym_name);
                current_argc -= 1; // Consume the unrecognized argument
                current_argv += 1;
            }
        }
        else // Argument is not a symbol (e.g., a float)
        {
            pd_error(x, "pdtorch.fft~: Warning: Ignoring non-flag argument (type: %d, value: %f)",
                     current_argv->a_type, atom_getfloat(current_argv));
            current_argc -= 1; // Consume the unrecognized argument
            current_argv += 1;
        }
    } // End while loop parsing arguments

    // --- Apply Parsed Settings ---
    post("pdtorch.fft~: Final device setting determined as: %s", device_arg_str.c_str());
    if (device_arg_str == "cuda")
    {
        if (torch::cuda::is_available())
        {
            try
            {
                x->device = torch::Device(torch::kCUDA);
                post("pdtorch.fft~: Successfully initialized CUDA device.");
            }
            catch (const c10::Error &e)
            {
                pd_error(x, "pdtorch.fft~: WARNING: CUDA runtime error during initialization: %s. Falling back to CPU.", e.what());
                x->device = torch::Device(torch::kCPU); // Fallback safely
            }
        }
        else
        {
            pd_error(x, "pdtorch.fft~: WARNING: CUDA specified but torch::cuda::is_available() returned false. Falling back to CPU.");
            x->device = torch::Device(torch::kCPU); // Fallback safely
        }
    }
    else if (device_arg_str == "cpu")
    {
        post("pdtorch.fft~: Using CPU device.");
        x->device = torch::Device(torch::kCPU); // Explicitly CPU
    }
    else // An invalid device string was provided (e.g., -device something_else)
    {
        // Only issue a warning if they actually *tried* to set an invalid device via -d/-device
        // We already handled standalone -cuda / -cpu flags.
        // Need to check original args if this check is needed, but usually handled by the parsing loop warnings.
        pd_error(x, "pdtorch.fft~: WARNING: Invalid device string '%s' encountered. Using default CPU device.", device_arg_str.c_str());
        x->device = torch::Device(torch::kCPU); // Fallback for unknown symbols
    }
    // -------------------------------------------------

    // Create signal outlets
    x->real_out = outlet_new(&x->x_obj, &s_signal);
    x->imag_out = outlet_new(&x->x_obj, &s_signal);

    // Initialize block size
    x->block_size = 0;

    return (void *)x;
}

//------------------------------------------------------------------------------
// Destructor (Unchanged)
//------------------------------------------------------------------------------
static void FFTFree(t_pdtorchfft_tilde *x)
{
    post("pdtorch.fft~: Cleaning up object.");
}

//------------------------------------------------------------------------------
// Setup Function (Unchanged from A_GIMME version)
//------------------------------------------------------------------------------
extern "C" {
    void setup_pdtorch0x2efft_tilde(void)
    {
        pdtorchfft_class = class_new(
            gensym("pdtorch.fft~"),
            (t_newmethod)FFTNew,             // Constructor
            (t_method)FFTFree,               // Destructor
            sizeof(t_pdtorchfft_tilde),
            CLASS_DEFAULT,
            A_GIMME,                         // Use A_GIMME for flexible argument parsing
            0);                              // Argument list terminator

        if (!pdtorchfft_class) {
             pd_error(nullptr, "pdtorch.fft~: Failed to create class.");
             return;
        }

        CLASS_MAINSIGNALIN(pdtorchfft_class, t_pdtorchfft_tilde, x_f);
        class_addmethod(pdtorchfft_class, (t_method)AddDsp, gensym("dsp"), A_CANT, 0);

        // post("pdtorch.fft~ v0.2.1: LibTorch FFT external loaded.");
        // post("pdtorch.fft~ Usage: [pdtorch.fft~ [-device <cpu|cuda>] | [-cuda] | [-cpu]]");
        // post("pdtorch.fft~ Requires LibTorch (C++ Interface) installed and linked.");
    }
} // extern "C" 