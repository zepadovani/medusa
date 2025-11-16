#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/numpy.h>
#include "rms_analyzer.h"
#include "windowing.h"
#include <vector>
#include <string>

namespace py = pybind11;

// Helper to convert string to Windowing::Type
Windowing::Type string_to_window_type(const std::string& type_str) {
    if (type_str == "rectangular") return Windowing::Type::RECTANGULAR;
    if (type_str == "hanning") return Windowing::Type::HANNING;
    if (type_str == "triangular") return Windowing::Type::TRIANGULAR;
    if (type_str == "hamming") return Windowing::Type::HAMMING;
    if (type_str == "blackman") return Windowing::Type::BLACKMAN;
    if (type_str == "cosine") return Windowing::Type::COSINE;
    return Windowing::Type::RECTANGULAR; // Default
}

// Helper to convert string to Windowing::Alignment
Windowing::Alignment string_to_window_alignment(const std::string& align_str) {
    if (align_str == "center") return Windowing::Alignment::CENTER;
    if (align_str == "right") return Windowing::Alignment::RIGHT;
    return Windowing::Alignment::LEFT; // Default
}

// Helper to convert string to RMSAnalyzer::NormalizationType
RMSAnalyzer::NormalizationType string_to_norm_type(const std::string& norm_str) {
    if (norm_str == "none") return RMSAnalyzer::NormalizationType::NONE;
    if (norm_str == "window_overlap_rms") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS;
    if (norm_str == "window_overlap_mean") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_MEAN; // Added based on enum
    if (norm_str == "window_overlap_vals") return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_VALS; // Added based on enum
    if (norm_str == "overlap_inverse") return RMSAnalyzer::NormalizationType::OVERLAP_INVERSE; // Added based on enum
    if (norm_str == "fixed_multiplier") return RMSAnalyzer::NormalizationType::FIXED_MULTIPLIER; // Added based on enum
    return RMSAnalyzer::NormalizationType::WINDOW_OVERLAP_RMS; // Default
}

class PyRMSAnalyzer {
public:
    PyRMSAnalyzer(int window_size,
                  int hop_size,
                  const std::string& win_type_str,
                  float zero_padding_factor,
                  const std::string& win_align_str,
                  const std::string& norm_type_str,
                  float fixed_norm_multiplier,
                  int block_size) {
        
        Windowing::Type win_type = string_to_window_type(win_type_str);
        Windowing::Alignment win_align = string_to_window_alignment(win_align_str);
        RMSAnalyzer::NormalizationType norm_type = string_to_norm_type(norm_type_str);

        // Basic validation (can be expanded)
        if (window_size <= 0) throw std::invalid_argument("Window size must be positive.");
        if (hop_size <= 0) throw std::invalid_argument("Hop size must be positive.");
        if (hop_size > window_size) throw std::invalid_argument("Hop size cannot be greater than window size.");
        if (block_size <= 0) throw std::invalid_argument("Block size must be positive.");

        analyzer_ = std::make_unique<RMSAnalyzer>(
            window_size,
            hop_size,
            win_type,
            zero_padding_factor,
            win_align,
            norm_type,
            fixed_norm_multiplier,
            block_size
        );
    }

    // Process a NumPy array of audio data
    py::array_t<float> process_signal(py::array_t<float, py::array::c_style | py::array::forcecast> input_signal) {
        py::buffer_info buf_info = input_signal.request();
        if (buf_info.ndim != 1) {
            throw std::runtime_error("Input signal must be a 1D NumPy array.");
        }

        const float* input_ptr = static_cast<const float*>(buf_info.ptr);
        ssize_t num_input_samples = buf_info.shape[0];
        int block_size = analyzer_->getBlockSize();

        std::vector<float> output_signal;
        // Reserve space, knowing that RMS output is generally 1 sample per hop
        // This is an estimate; RMSAnalyzer handles exact output size.
        output_signal.reserve(num_input_samples / analyzer_->getHopSize() + 1);

        std::vector<float> input_block(block_size);
        std::vector<float> output_block(block_size); // RMSAnalyzer output is 1 per hop, but it processes block_size input

        int current_pos = 0;
        while (current_pos < num_input_samples) {
            int samples_to_process = std::min((int)num_input_samples - current_pos, block_size);
            
            // Copy input samples to the block buffer
            std::copy(input_ptr + current_pos, input_ptr + current_pos + samples_to_process, input_block.begin());
            // Zero-pad if processing fewer samples than block_size (at the end of the signal)
            if (samples_to_process < block_size) {
                std::fill(input_block.begin() + samples_to_process, input_block.end(), 0.0f);
            }

            // The RMSAnalyzer::process method expects an output buffer of the same size as input block,
            // but it will only fill the relevant number of output samples (num_input_samples / hop_size).
            // The current RMSAnalyzer::process is designed for real-time, outputting 1 sample per hop.
            // For NRT, we need to adapt how we call it or how it stores output.
            // Let's assume RMSAnalyzer::process can be called repeatedly and it manages its internal state.
            // The output of process() is 1 sample per hop. We need to collect these.
            
            // The RMSAnalyzer::process method is: void process(const float* input, float* output, int numSamples);
            // It writes `numSamples / hopSize` (approximately) to `output` if `numSamples` is a multiple of `hopSize`.
            // More accurately, it writes `num_frames_produced` which is `(m_samples_in_buffer - m_window_size) / m_hop_size + 1`
            // after enough input has been accumulated.

            // For NRT, we simulate block-by-block processing.
            // The `process` method of RMSAnalyzer is designed to output `numSamplesInBlock / hopSize` (roughly) values if called with `numSamplesInBlock` input samples.
            // However, the current `RMSAnalyzer::process` is designed for a 1:1 block input/output where output contains RMS values at each hop.
            // Let's refine this interaction for NRT.
            // The `RMSAnalyzer::process` method should fill the `output_block` with as many RMS values as it can produce from `input_block`.
            // The number of produced samples is `analyzer_->getNumFramesProducedPerBlock()` if `samples_to_process == block_size`.

            analyzer_->process(input_block.data(), output_block.data(), samples_to_process);
            int frames_produced = analyzer_->getNumFramesProducedInLastCall(); // Need this method in RMSAnalyzer

            for (int i = 0; i < frames_produced; ++i) {
                output_signal.push_back(output_block[i]);
            }
            
            current_pos += samples_to_process;
        }
        
        // Create a NumPy array from the collected output samples
        py::array_t<float> result_array(output_signal.size());
        py::buffer_info result_buf = result_array.request();
        float* result_ptr = static_cast<float*>(result_buf.ptr);
        std::copy(output_signal.begin(), output_signal.end(), result_ptr);

        return result_array;
    }

    // Expose other parameters if needed, e.g., get_window_size(), etc.
    int get_window_size() const { return analyzer_ ? analyzer_->getWindowSize() : 0; }
    int get_hop_size() const { return analyzer_ ? analyzer_->getHopSize() : 0; }
    int get_block_size() const { return analyzer_ ? analyzer_->getBlockSize() : 0; }

private:
    std::unique_ptr<RMSAnalyzer> analyzer_;
};

PYBIND11_MODULE(medusa_audio_tools_cpp, m) {
    m.doc() = "Python bindings for Medusa audio processing tools (RMSAnalyzer)";

    py::class_<PyRMSAnalyzer>(m, "RMSAnalyzer")
        .def(py::init<int, int, const std::string&, float, const std::string&, const std::string&, float, int>(),
             py::arg("window_size"),
             py::arg("hop_size"),
             py::arg("win_type_str") = "rectangular",
             py::arg("zero_padding_factor") = 0.0f,
             py::arg("win_align_str") = "left",
             py::arg("norm_type_str") = "window_overlap_rms",
             py::arg("fixed_norm_multiplier") = 1.0f,
             py::arg("block_size") = 512 // Default block size for NRT processing simulation
        )
        .def("process_signal", &PyRMSAnalyzer::process_signal,
             py::arg("input_signal"),
             "Processes an entire 1D NumPy array of audio samples and returns the RMS envelope.")
        .def_property_readonly("window_size", &PyRMSAnalyzer::get_window_size)
        .def_property_readonly("hop_size", &PyRMSAnalyzer::get_hop_size)
        .def_property_readonly("block_size", &PyRMSAnalyzer::get_block_size);

    // Enums (can be exposed if needed for clarity, but string args are used for now)
    // py::enum_<Windowing::Type>(m, "WindowType") ...
}

