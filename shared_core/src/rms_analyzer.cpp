#include "rms_analyzer.h"
#include "audio_utils.h" // Include the new audio utilities
#include "windowing.h"   // Include the new windowing utilities
#include <algorithm> // For std::fill, std::copy, std::max
#include <iostream>  // For potential debugging (post equivalent)
#include <cstring>   // For strcmp (if absolutely needed, prefer std::string)

// Helper to mimic PD's post() for debugging, can be conditionally compiled
#ifdef DEBUG_RMS_ANALYZER
#define RMS_POST(...) fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n")
#else
#define RMS_POST(...)
#endif

RMSAnalyzer::RMSAnalyzer(
    int initialWindowSize,
    int initialHopSize,
    Windowing::Type initialWinType, // Use Windowing::Type
    float zeroPaddingFactor,
    Windowing::Alignment initialWinAlign, // Use Windowing::Alignment
    NormalizationType initialNormType,
    float fixedNormMultiplier,
    int initialBlockSize)
    : windowSize_(1024),
      hopSize_(512),
      numOverlaps_(0), // Will be calculated
      zeroPaddingSamples_(0),
      windowType_(initialWinType),
      windowAlignment_(initialWinAlign),
      normalizationType_(initialNormType),
      fixedNormalizationMultiplier_(fixedNormMultiplier),
      internalBlockSize_(initialBlockSize),
      circularBufferWriteIndex_(0),
      samplesSinceLastOutput_(0), // Initialize to 0
      layerCountForInitialNorm_(0),
      framesProducedInLastCall_(0), // Initialize to 0
      synthesisPhase_(0) // Initialize synthesis phase
{
    // Initial validation and setup
    setBlockSize(initialBlockSize); // Ensure internalBlockSize_ is at least a minimum (e.g., 1)
    setWindowSize(initialWindowSize); // This will also calculate numOverlaps_ and call reinitialize
    setHopSize(initialHopSize);       // This will also calculate numOverlaps_ and call reinitialize
    setZeroPadding(zeroPaddingFactor, initialWinAlign); // This calls buildWindow and calcNorm
    setNormalization(initialNormType, fixedNormMultiplier); // This calls calcNorm

    RMS_POST("RMSAnalyzer: Initialized. Window: %d, Hop: %d, Overlaps: %d, Block: %d", windowSize_, hopSize_, numOverlaps_, internalBlockSize_);
}

RMSAnalyzer::~RMSAnalyzer() {
    RMS_POST("RMSAnalyzer: Destroyed.");
}

void RMSAnalyzer::reinitialize() {
    if (windowSize_ <= 0 || hopSize_ <= 0 || internalBlockSize_ <= 0) {
        return; // Avoid division by zero or negative sizes
    }

    numOverlaps_ = windowSize_ / hopSize_;
    if (numOverlaps_ < 1) numOverlaps_ = 1;

    allocateBuffers();
    // Call the new window generation function
    Windowing::generateWindow(window_, windowSize_, windowType_, zeroPaddingSamples_, windowAlignment_);
    calculateNormalizationFactors();

    circularBufferWriteIndex_ = 0;
    samplesSinceLastOutput_ = 0; // Reset here as well
    layerCountForInitialNorm_ = 0;
    framesProducedInLastCall_ = 0; // Reset here as well
    synthesisPhase_ = 0; // Reset synthesis phase
    if (!layerRMSValues_.empty()) {
        std::fill(layerRMSValues_.begin(), layerRMSValues_.end(), 0.0f);
    }
    if (!circularBuffer_.empty()) {
        std::fill(circularBuffer_.begin(), circularBuffer_.end(), 0.0f);
    }
    if (!sumBuffer_.empty()) {
        std::fill(sumBuffer_.begin(), sumBuffer_.end(), 0.0f);
    }

    RMS_POST("RMSAnalyzer: Reinitialized. Window: %d, Hop: %d, Overlaps: %d", windowSize_, hopSize_, numOverlaps_);
}

void RMSAnalyzer::allocateBuffers() {
    int circBufferSize = windowSize_ + internalBlockSize_; 
    if (circularBuffer_.size() != circBufferSize) {
        circularBuffer_.resize(circBufferSize, 0.0f);
    }

    if (window_.size() != windowSize_) {
        window_.resize(windowSize_, 0.0f);
    }

    if (layerRMSValues_.size() != numOverlaps_) {
        layerRMSValues_.resize(numOverlaps_, 0.0f);
    }

    if (windowOverlapSum_.size() != windowSize_) {
        windowOverlapSum_.resize(windowSize_, 0.0f);
    }
    if (normalizationBuffer_.size() != windowSize_) {
        normalizationBuffer_.resize(windowSize_, 0.0f);
    }

    if (sumBuffer_.size() != internalBlockSize_) {
        sumBuffer_.resize(internalBlockSize_, 0.0f);
    }
    RMS_POST("RMSAnalyzer: Buffers allocated. Circ: %zu, Win: %zu, LayerRMS: %zu, Sum: %zu", 
        circularBuffer_.size(), window_.size(), layerRMSValues_.size(), sumBuffer_.size());
}

// Keep this one as it's specific to RMSAnalyzer's normalization
RMSAnalyzer::NormalizationType RMSAnalyzer::stringToNormalizationType(const std::string& strNorm) {
    if (strNorm == "win_rms" || strNorm == "0") return NormalizationType::WINDOW_OVERLAP_RMS;
    if (strNorm == "win_mean" || strNorm == "1") return NormalizationType::WINDOW_OVERLAP_MEAN;
    if (strNorm == "win_vals" || strNorm == "2") return NormalizationType::WINDOW_OVERLAP_VALS;
    // Corrected "overlap" to match original C and pd wrapper for OVERLAP_INVERSE
    if (strNorm == "overlap_inverse" || strNorm == "overlap" || strNorm == "3") return NormalizationType::OVERLAP_INVERSE; 
    if (strNorm == "fixed" || strNorm == "4") return NormalizationType::FIXED_MULTIPLIER;
    if (strNorm == "none" || strNorm == "5") return NormalizationType::NONE;
    RMS_POST("RMSAnalyzer: Unknown normalization type string '%s', defaulting to WINDOW_OVERLAP_RMS", strNorm.c_str());
    return NormalizationType::WINDOW_OVERLAP_RMS;
}

void RMSAnalyzer::calculateNormalizationFactors() {
    if (windowSize_ == 0 || numOverlaps_ == 0) return;
    std::fill(normalizationBuffer_.begin(), normalizationBuffer_.end(), 1.0f);
    std::fill(windowOverlapSum_.begin(), windowOverlapSum_.end(), 0.0f);

    for (int i = 0; i < windowSize_; ++i) windowOverlapSum_[i] = 0.0f;
    for (int o = 0; o < numOverlaps_; ++o) {
        int win_first_index_for_sum = (windowSize_ - (o * hopSize_)) % windowSize_;
        for (int i = 0; i < windowSize_; ++i) {
            int w_idx = (win_first_index_for_sum + i) % windowSize_;
            windowOverlapSum_[i] += window_[w_idx];
        }
    }

    float overallNormFactor = 1.0f;

    switch (normalizationType_) {
        case NormalizationType::NONE:
            break;
        case NormalizationType::FIXED_MULTIPLIER:
            std::fill(normalizationBuffer_.begin(), normalizationBuffer_.end(), fixedNormalizationMultiplier_);
            break;
        case NormalizationType::OVERLAP_INVERSE:
            if (numOverlaps_ > 0) {
                overallNormFactor = 1.0f / static_cast<float>(numOverlaps_);
            }
            std::fill(normalizationBuffer_.begin(), normalizationBuffer_.end(), overallNormFactor);
            break;
        case NormalizationType::WINDOW_OVERLAP_VALS:
            for (int i = 0; i < windowSize_; ++i) {
                if (std::abs(windowOverlapSum_[i]) > 1e-9) {
                    normalizationBuffer_[i] = 1.0f / windowOverlapSum_[i];
                } else {
                    normalizationBuffer_[i] = 1.0f;
                }
            }
            break;
        case NormalizationType::WINDOW_OVERLAP_MEAN:
            {
                float sumAbsWin = 0.0f;
                for (float val : window_) {
                    sumAbsWin += std::abs(val);
                }
                if (windowSize_ > 0 && numOverlaps_ > 0 && sumAbsWin > 1e-9) {
                    overallNormFactor = 1.0f / ((sumAbsWin / windowSize_) * numOverlaps_);
                }
                std::fill(normalizationBuffer_.begin(), normalizationBuffer_.end(), overallNormFactor);
            }
            break;
        case NormalizationType::WINDOW_OVERLAP_RMS:
            {
                float sumSqWin = 0.0f;
                for (float val : window_) {
                    sumSqWin += val * val;
                }
                if (windowSize_ > 0 && numOverlaps_ > 0 && sumSqWin > 1e-9) {
                    overallNormFactor = 1.0f / (std::sqrt(sumSqWin / windowSize_) * numOverlaps_);
                }
                std::fill(normalizationBuffer_.begin(), normalizationBuffer_.end(), overallNormFactor);
            }
            break;
    }
    RMS_POST("RMSAnalyzer: Normalization factors calculated. Type: %d", static_cast<int>(normalizationType_));
}

bool RMSAnalyzer::process(const float* input, float* output, int inputBlockSize) {
    if (!input || !output || inputBlockSize <= 0) {
        RMS_POST("RMSAnalyzer::process: Invalid arguments.");
        return false;
    }
    if (inputBlockSize != internalBlockSize_) {
        RMS_POST("RMSAnalyzer::process: Warning - inputBlockSize %d differs from internalBlockSize_ %d. Reconfiguring...", inputBlockSize, internalBlockSize_);
        setBlockSize(inputBlockSize); // This will call reinitialize, resetting states
        framesProducedInLastCall_ = 0; // Reset on reconfigure
    }
    if (windowSize_ == 0 || hopSize_ == 0 || numOverlaps_ == 0) { // Should not happen due to setters
        RMS_POST("RMSAnalyzer::process: Invalid configuration (window/hop/overlaps is zero).");
        std::fill(output, output + inputBlockSize, 0.0f);
        framesProducedInLastCall_ = 0;
        return false;
    }

    framesProducedInLastCall_ = 0; // Initialize for this call

    // 1. Add input to circular buffer
    for (int i = 0; i < inputBlockSize; ++i) {
        circularBuffer_[(circularBufferWriteIndex_ + i) % circularBuffer_.size()] = input[i];
    }
    circularBufferWriteIndex_ = (circularBufferWriteIndex_ + inputBlockSize) % circularBuffer_.size();

    // 2. Update RMS values based on hops completed
    samplesSinceLastOutput_ += inputBlockSize;
    
    while (samplesSinceLastOutput_ >= hopSize_) {
        if (layerCountForInitialNorm_ < numOverlaps_) {
            layerCountForInitialNorm_++;
        }

        if (numOverlaps_ > 0) {
            // Shift older RMS values
            for (int o = 0; o < numOverlaps_ - 1; ++o) {
                layerRMSValues_[o] = layerRMSValues_[o+1];
            }

            // Calculate RMS for the newest layer (layerRMSValues_[numOverlaps_ - 1])
            // CRITICAL: We analyze a window that ENDED one hop ago (in the past)
            // This ensures the window is completely filled before we use its RMS
            // The window ends at: current write position - hopSize
            int windowEndPointInCirc = (circularBufferWriteIndex_ - hopSize_ + circularBuffer_.size()) % circularBuffer_.size();
            int readStart = (windowEndPointInCirc - windowSize_ + 1 + circularBuffer_.size()) % circularBuffer_.size();
            
            double sumOfSquares = 0.0;
            for (int s = 0; s < windowSize_; ++s) {
                int circBufferReadIdx = (readStart + s) % circularBuffer_.size();
                if (circBufferReadIdx < circularBuffer_.size()) { // Bounds check
                     sumOfSquares += static_cast<double>(circularBuffer_[circBufferReadIdx]) * circularBuffer_[circBufferReadIdx];
                }
            }
            layerRMSValues_[numOverlaps_ - 1] = (windowSize_ > 0) ? static_cast<float>(std::sqrt(sumOfSquares / windowSize_)) : 0.0f;
            RMS_POST("RMSAnalyzer: Newest RMS (layer %d) calculated: %f at windowEnd %d", numOverlaps_ -1, layerRMSValues_[numOverlaps_ - 1], windowEndPointInCirc);
        }
        samplesSinceLastOutput_ -= hopSize_;
    }

    // 3. Synthesize output block using current layerRMSValues_
    std::fill(sumBuffer_.begin(), sumBuffer_.end(), 0.0f);

    // CRITICAL FIX: Synthesis must be phase-aligned with hop boundaries
    // Each hop occurs every hopSize_ samples, and RMS layers are aligned to these boundaries
    // We need to ensure the window phase for each layer corresponds to where that hop occurred
    
    for (int i = 0; i < internalBlockSize_; ++i) {
        // Calculate the absolute sample position (modulo windowSize_)
        int absolutePhase = (synthesisPhase_ + i) % windowSize_;
        
        for (int o = 0; o < numOverlaps_; ++o) {
            // Each overlap layer corresponds to a hop that occurred o*hopSize_ samples ago
            // The window for that layer should be phase-aligned to that hop position
            // Since hops are spaced by hopSize_, the phase offset for layer o is o*hopSize_
            int layerPhaseOffset = (o * hopSize_) % windowSize_;
            int layerWindowPhase = (absolutePhase + windowSize_ - layerPhaseOffset) % windowSize_;
            
            if (layerWindowPhase < window_.size() && o < layerRMSValues_.size()) {
                sumBuffer_[i] += window_[layerWindowPhase] * layerRMSValues_[o];
            }
        }
    }
    
    // Advance synthesis phase for next block
    synthesisPhase_ = (synthesisPhase_ + internalBlockSize_) % windowSize_;

    // 4. Apply normalization
    for (int i = 0; i < internalBlockSize_; ++i) {
        float normFactorToApply = 1.0f;
        if (normalizationType_ == NormalizationType::WINDOW_OVERLAP_VALS) {
            if (windowSize_ > 0 && !normalizationBuffer_.empty()) {
                 int normBufferIdx = (synthesisPhase_ + i + windowSize_) % windowSize_;
                 normFactorToApply = normalizationBuffer_[normBufferIdx];
            } else {
                normFactorToApply = 1.0f;
            }
        } else if (normalizationType_ != NormalizationType::NONE) {
            if (!normalizationBuffer_.empty()) {
                normFactorToApply = normalizationBuffer_[0];
            } else {
                normFactorToApply = 1.0f; // Should not happen if buffers are allocated
            }
        } else { // NormalizationType::NONE
             normFactorToApply = 1.0f;
        }

        // Apply initial ramp-up scaling if not all layers are filled yet
        if (normalizationType_ != NormalizationType::NONE && numOverlaps_ > 0 && layerCountForInitialNorm_ < numOverlaps_) {
            normFactorToApply *= static_cast<float>(layerCountForInitialNorm_) / static_cast<float>(numOverlaps_);
        }
        output[i] = sumBuffer_[i] * normFactorToApply;
        framesProducedInLastCall_++; // Increment for each output sample produced
    }
    return true; 
}

void RMSAnalyzer::setWindowSize(int newWindowSize) {
    if (newWindowSize <= 0) {
        RMS_POST("RMSAnalyzer: Invalid window size %d, not changed.", newWindowSize);
        return;
    }
    windowSize_ = std::max(1, newWindowSize);
    if (hopSize_ > 0) {
        numOverlaps_ = windowSize_ / hopSize_;
        if (numOverlaps_ < 1) numOverlaps_ = 1;
    }
    RMS_POST("RMSAnalyzer: Window size set to %d. NumOverlaps: %d", windowSize_, numOverlaps_);
    reinitialize();
}

void RMSAnalyzer::setHopSize(int newHopSize) {
    if (newHopSize <= 0) {
        RMS_POST("RMSAnalyzer: Invalid hop size %d, not changed.", newHopSize);
        return;
    }
    hopSize_ = std::max(1, newHopSize);
    if (windowSize_ > 0) {
        numOverlaps_ = windowSize_ / hopSize_;
        if (numOverlaps_ < 1) numOverlaps_ = 1;
    }
    if (hopSize_ > windowSize_) {
        RMS_POST("RMSAnalyzer: Warning - hop size %d > window size %d. Setting hop to window size.", hopSize_, windowSize_);
        hopSize_ = windowSize_;
        numOverlaps_ = 1;
    }
    RMS_POST("RMSAnalyzer: Hop size set to %d. NumOverlaps: %d", hopSize_, numOverlaps_);
    reinitialize();
}

void RMSAnalyzer::setWindowType(Windowing::Type newType) { // Use Windowing::Type
    windowType_ = newType;
    RMS_POST("RMSAnalyzer: Window type set to %d", static_cast<int>(newType));
    reinitialize();
}

void RMSAnalyzer::setZeroPadding(float factor, Windowing::Alignment alignment) { // Use Windowing::Alignment
    if (factor < 0.0f) factor = 0.0f;
    if (factor >= 1.0f) factor = 0.99999f; // Ensure factor is strictly less than 1.0 to avoid zero effective window
    zeroPaddingSamples_ = static_cast<int>(factor * windowSize_);
    windowAlignment_ = alignment;
    RMS_POST("RMSAnalyzer: Zero padding factor %.2f (%d samples), alignment %d", factor, zeroPaddingSamples_, static_cast<int>(alignment));
    reinitialize();
}

void RMSAnalyzer::setZeroPaddingSamples(int samples, Windowing::Alignment alignment) { // Use Windowing::Alignment
    if (samples < 0) samples = 0;
    // Ensure zeroPaddingSamples_ is less than windowSize_ to have some signal part
    zeroPaddingSamples_ = std::min(samples, windowSize_ > 0 ? windowSize_ -1 : 0);
    windowAlignment_ = alignment;
    RMS_POST("RMSAnalyzer: Zero padding samples %d, alignment %d", zeroPaddingSamples_, static_cast<int>(alignment));
    reinitialize();
}

void RMSAnalyzer::setNormalization(NormalizationType newType, float fixedMultiplier) {
    normalizationType_ = newType;
    if (newType == NormalizationType::FIXED_MULTIPLIER) {
        fixedNormalizationMultiplier_ = fixedMultiplier;
    }
    RMS_POST("RMSAnalyzer: Normalization type set to %d, fixed_mult: %.2f", static_cast<int>(newType), fixedNormalizationMultiplier_);
    reinitialize();
}

void RMSAnalyzer::setBlockSize(int newBlockSize) {
    if (newBlockSize <= 0) {
        RMS_POST("RMSAnalyzer: Invalid block size %d. Setting to 64.", newBlockSize);
        internalBlockSize_ = 64;
    } else {
        internalBlockSize_ = newBlockSize;
    }
    RMS_POST("RMSAnalyzer: Block size set to %d", internalBlockSize_);
    reinitialize();
}

std::string RMSAnalyzer::toString(NormalizationType type) {
    switch (type) {
        case NormalizationType::WINDOW_OVERLAP_RMS:  return "win_rms";
        case NormalizationType::WINDOW_OVERLAP_MEAN: return "win_mean";
        case NormalizationType::WINDOW_OVERLAP_VALS: return "win_vals";
        case NormalizationType::OVERLAP_INVERSE:     return "overlap_inverse";
        case NormalizationType::FIXED_MULTIPLIER:    return "fixed";
        case NormalizationType::NONE:                return "none";
        default:                                     return "unknown_norm_type";
    }
}
