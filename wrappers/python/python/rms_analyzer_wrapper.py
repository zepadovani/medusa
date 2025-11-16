import numpy as np
# Attempt to import the C++ extension module
# The actual name and location might vary based on the build system (CMake output)
# Common locations after build might be in a 'build' subdirectory or a specific lib folder.
# For development, you might need to adjust PYTHONPATH or run from a specific directory.
try:
    # Assuming CMake places the module in a way that it can be found if this script
    # is run from the build directory or if the path is set up.
    # The module name is medusa_audio_tools_cpp as defined in PYBIND11_MODULE.
    from medusa_audio_tools_cpp import RMSAnalyzer as RMSAnalyzerCpp
except ImportError as e:
    print(f"Error importing C++ module: {e}")
    print("Please ensure the module is built and aPYTHONPATH is set correctly, or run from the build directory.")
    # Fallback or error if not found
    RMSAnalyzerCpp = None 

class RMSAnalyzer:
    def __init__(self,
                 window_size: int,
                 hop_size: int,
                 win_type: str = "rectangular",
                 zero_padding_factor: float = 0.0,
                 win_align: str = "left",
                 norm_type: str = "window_overlap_rms",
                 fixed_norm_multiplier: float = 1.0,
                 block_size: int = 512):
        """
        Python wrapper for the C++ RMSAnalyzer.

        Args:
            window_size (int): Size of the analysis window in samples.
            hop_size (int): Hop size in samples.
            win_type (str, optional): Window type ("rectangular", "hanning", etc.). Defaults to "rectangular".
            zero_padding_factor (float, optional): Zero padding factor. Defaults to 0.0.
            win_align (str, optional): Window alignment ("left", "center", "right"). Defaults to "left".
            norm_type (str, optional): Normalization type ("none", "linear", "power", "window_overlap_rms"). 
                                     Defaults to "window_overlap_rms".
            fixed_norm_multiplier (float, optional): Fixed normalization multiplier. Defaults to 1.0.
            block_size (int, optional): Internal block size for processing the signal in chunks. 
                                      Defaults to 512. This is for the NRT simulation.
        """
        if RMSAnalyzerCpp is None:
            raise ImportError("C++ RMSAnalyzer module (medusa_audio_tools_cpp) could not be loaded.")

        self._analyzer_cpp = RMSAnalyzerCpp(
            window_size=window_size,
            hop_size=hop_size,
            win_type_str=win_type,
            zero_padding_factor=zero_padding_factor,
            win_align_str=win_align,
            norm_type_str=norm_type,
            fixed_norm_multiplier=fixed_norm_multiplier,
            block_size=block_size
        )

    def process_signal(self, input_signal: np.ndarray) -> np.ndarray:
        """
        Processes an entire 1D NumPy array of audio samples and returns the RMS envelope.

        Args:
            input_signal (np.ndarray): A 1D NumPy array of floats representing the audio signal.

        Returns:
            np.ndarray: A 1D NumPy array containing the calculated RMS envelope.
        """
        if not isinstance(input_signal, np.ndarray):
            raise TypeError("Input signal must be a NumPy array.")
        if input_signal.ndim != 1:
            raise ValueError("Input signal must be 1-dimensional.")
        if input_signal.dtype != np.float32:
            print("Warning: Input signal is not float32. Casting to float32.")
            input_signal = input_signal.astype(np.float32)
        
        return self._analyzer_cpp.process_signal(input_signal)

    @property
    def window_size(self) -> int:
        return self._analyzer_cpp.window_size

    @property
    def hop_size(self) -> int:
        return self._analyzer_cpp.hop_size

    @property
    def block_size(self) -> int:
        return self._analyzer_cpp.block_size


if __name__ == '__main__':
    # This is an example of how to use the RMSAnalyzer
    # Ensure that the C++ module is built and accessible.
    # You might need to run this script from a directory where the compiled
    # medusa_audio_tools_cpp.so (or .pyd) is visible, or adjust PYTHONPATH.

    print("Attempting to use RMSAnalyzer...")

    sample_rate = 44100
    duration = 2.0  # seconds
    frequency = 5.0 # Hz for amplitude modulation
    
    # Generate a test signal: a sine wave amplitude-modulated by another sine wave
    time = np.linspace(0, duration, int(sample_rate * duration), endpoint=False, dtype=np.float32)
    carrier = np.sin(2 * np.pi * 440 * time) # 440 Hz tone
    modulator = (np.sin(2 * np.pi * frequency * time) + 1) / 2 # Modulator from 0 to 1
    test_signal = carrier * modulator
    test_signal = test_signal.astype(np.float32)

    print(f"Generated a test signal of length {len(test_signal)} samples.")

    try:
        # --- Configuration for RMSAnalyzer ---
        win_s = 1024      # Window size in samples
        hop_s = 256       # Hop size in samples
        # Block size for NRT processing simulation (can be different from hop_s or win_s)
        # This is how many samples are fed to the C++ `process` method at a time.
        block_s = 512 

        print(f"Initializing RMSAnalyzer with window_size={win_s}, hop_size={hop_s}, block_size={block_s}")
        rms_analyzer = RMSAnalyzer(
            window_size=win_s,
            hop_size=hop_s,
            win_type="hanning",
            block_size=block_s
        )

        print("Processing signal...")
        rms_envelope = rms_analyzer.process_signal(test_signal)
        print(f"RMS envelope calculated, length: {len(rms_envelope)} samples.")

        # --- Plotting (optional, requires matplotlib) ---
        try:
            import matplotlib.pyplot as plt
            print("Plotting results...")
            
            fig, ax = plt.subplots(2, 1, sharex=True)
            
            # Time axis for original signal
            time_axis_signal = np.linspace(0, duration, len(test_signal), endpoint=False)
            ax[0].plot(time_axis_signal, test_signal, label='Original Signal')
            ax[0].set_title('Original Signal')
            ax[0].set_ylabel('Amplitude')
            ax[0].grid(True)
            ax[0].legend()

            # Time axis for RMS envelope
            # The RMS envelope has one point per hop. The time for each point corresponds
            # to the center (or start) of the window that produced it.
            # If hop_size is H, the i-th RMS value is roughly at time i * H / sample_rate.
            time_axis_rms = np.linspace(0, duration, len(rms_envelope), endpoint=False) 
            # This time axis might need adjustment based on how RMSAnalyzer reports time/index.
            # For now, assume it scales to the original duration.
            # A more precise time axis for the RMS samples:
            # time_axis_rms = (np.arange(len(rms_envelope)) * hop_s) / sample_rate

            ax[1].plot(time_axis_rms, rms_envelope, label='RMS Envelope', color='r')
            ax[1].set_title('RMS Envelope')
            ax[1].set_xlabel('Time (s)')
            ax[1].set_ylabel('RMS Amplitude')
            ax[1].grid(True)
            ax[1].legend()
            
            plt.tight_layout()
            plt.show()
        except ImportError:
            print("Matplotlib not found. Skipping plot.")
        except Exception as e:
            print(f"Error during plotting: {e}")

    except ImportError as e:
        print(f"Could not run example: {e}")
    except Exception as e:
        print(f"An error occurred during the example: {e}")

