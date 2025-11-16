#ifndef RMS_ANALYZER_H
#define RMS_ANALYZER_H

#include <vector>
#include <string>
#include <cmath> // For std::sqrt, std::pow, std::sin, std::cos, std::log2, std::ceil
#include <numeric> // For std::accumulate (potentially)
#include <stdexcept> // For std::runtime_error

#include "audio_utils.h" // Include the new audio utilities
#include "windowing.h"   // Include the new windowing utilities
#include "shared_core/shared_core_export.h"

// Forward declaration for testing purposes if needed
// class RMSAnalyzerTester;

class SHARED_CORE_EXPORT RMSAnalyzer {
public:
    // Enums for WindowType and WindowAlignment are now in Windowing.h
    // Keep NormalizationType here as it's specific to RMS calculation context
    enum class NormalizationType {
        WINDOW_OVERLAP_RMS,  // Corresponds to original case 0
        WINDOW_OVERLAP_MEAN, // Corresponds to original case 1
        WINDOW_OVERLAP_VALS, // Corresponds to original case 2 (1.0 / sum_of_overlapping_windows)
        OVERLAP_INVERSE,     // Corresponds to original case 3 (1.0 / num_overlaps)
        FIXED_MULTIPLIER,    // Corresponds to original case 4
        NONE                 // Corresponds to original case 5 (factor of 1.0)
    };

    RMSAnalyzer(int initialWindowSize = 1024,
                int initialHopSize = 512,
                Windowing::Type initialWinType = Windowing::Type::RECTANGULAR,
                float zeroPaddingFactor = 0.0f, // Factor of windowSize
                Windowing::Alignment initialWinAlign = Windowing::Alignment::LEFT,
                NormalizationType initialNormType = NormalizationType::WINDOW_OVERLAP_RMS,
                float fixedNormMultiplier = 1.0f,
                int initialBlockSize = 64); // Typical PD block size

    ~RMSAnalyzer();

    // Main processing function
    // Input: block of audio samples
    // Output: block of RMS (or processed) samples
    // Returns true if output contains valid data, false otherwise (e.g. not enough samples yet)
    bool process(const float* input, float* output, int inputBlockSize);

    // Configuration methods
    void setWindowSize(int newWindowSize);
    void setHopSize(int newHopSize);
    void setWindowType(Windowing::Type newType); // Use Windowing::Type
    void setZeroPadding(float factor, Windowing::Alignment alignment); // Use Windowing::Alignment
    void setZeroPaddingSamples(int samples, Windowing::Alignment alignment); // Use Windowing::Alignment
    void setNormalization(NormalizationType newType, float fixedMultiplier = 1.0f);
    void setBlockSize(int newBlockSize); // If block size can change dynamically

    // Getter methods (optional, for debugging or PD messages)
    int getWindowSize() const { return windowSize_; }
    int getHopSize() const { return hopSize_; }
    int getBlockSize() const { return internalBlockSize_; }
    int getNumFramesProducedInLastCall() const { return framesProducedInLastCall_; }
    int getNumOverlaps() const { return numOverlaps_; }
    const std::vector<float>& getWindowFunction() const { return window_; }
    const std::vector<float>& getWindowOverlapSum() const { return windowOverlapSum_; } // Added getter
    const std::vector<float>& getNormalizationBuffer() const { return normalizationBuffer_; } // Added getter
    Windowing::Type getWindowType() const { return windowType_; } // Getter for window type
    Windowing::Alignment getWindowAlignment() const { return windowAlignment_; } // Getter for window alignment
    int getZeroPaddingSamples() const { return zeroPaddingSamples_; } // Getter for zero padding samples
    NormalizationType getNormalizationType() const { return normalizationType_; } // Getter for normalization type

    // Helper function for enum to string conversion (for dumping parameters)
    static std::string toString(NormalizationType type);

private:
    // friend class RMSAnalyzerTester; // For allowing a test class to access private members

    void allocateBuffers();
    void freeBuffers();
    // void buildWindow(); // This logic is now in Windowing::generateWindow
    void calculateNormalizationFactors();
    NormalizationType stringToNormalizationType(const std::string& strNorm); // Keep this one

    // Core parameters
    int windowSize_;
    int hopSize_;
    int numOverlaps_;
    int zeroPaddingSamples_;
    Windowing::Type windowType_; // Use Windowing::Type
    Windowing::Alignment windowAlignment_; // Use Windowing::Alignment
    NormalizationType normalizationType_;
    float fixedNormalizationMultiplier_;
    int internalBlockSize_; // Expected block size from environment (e.g., PD)
    int framesProducedInLastCall_; // To store the number of frames output by the last process() call

    // Buffers
    std::vector<float> circularBuffer_;
    int circularBufferWriteIndex_;
    std::vector<float> window_;                 // The actual window function
    std::vector<float> layerRMSValues_;         // Stores RMS for each overlap layer
    std::vector<float> windowOverlapSum_;       // Sum of overlapping window values (for normalization type 2)
    std::vector<float> normalizationBuffer_;    // Per-sample normalization factors for output stage
    std::vector<float> sumBuffer_;              // Temporary buffer for summing windowed layer RMS values

    // State variables for processing
    int samplesSinceLastOutput_; // To manage outputting at hop rate if needed
    int layerCountForInitialNorm_; // Counter for initial normalization adjustment like in C code
    int synthesisPhase_; // Current phase in the window for synthesis (0 to windowSize_-1)

    // Helper for string conversion to enum
    static NormalizationType parseNormalizationType(const std::string& normStr); // Keep this one

    void reinitialize(); // Called when major parameters change
};

#endif // RMS_ANALYZER_H
