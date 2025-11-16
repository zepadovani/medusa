import sys
import os
import numpy as np

# --- Add the path to the 'dist/python' directory to sys.path ---
# This allows importing 'medusa_audio_tools' as a package.
# Get the directory of the current script
script_dir = os.path.dirname(os.path.abspath(__file__))

# --- Determine the correct path to add to sys.path ---
# This path should be the directory *containing* the 'medusa_audio_tools' package.
# (e.g., '.../build/dist/python')

path_to_add = None
build_dir_dist_python_original_logic = None # For logging

# Try original logic first (assumes script is in source tree like 'wrappers/python/python/')
try:
    project_root = os.path.abspath(os.path.join(script_dir, '..', '..', '..')) # Up to medusa/
    build_dir_dist_python_original_logic = os.path.join(project_root, 'build', 'dist', 'python')
    if os.path.isdir(build_dir_dist_python_original_logic) and \
       os.path.isdir(os.path.join(build_dir_dist_python_original_logic, 'medusa_audio_tools')):
        path_to_add = build_dir_dist_python_original_logic
        print(f"Script location: source tree. Deduced package container: {path_to_add}")
except Exception: # Path manipulation might fail if structure is unexpected
    pass

# If original logic didn't find a valid path, try alternative (script in build output)
if not path_to_add:
    # Assumes script is in '.../build/dist/python/medusa_audio_tools/'
    # The directory to add is parent of script_dir: '.../build/dist/python'
    try:
        alt_path_to_add = os.path.abspath(os.path.join(script_dir, '..'))
        if os.path.isdir(alt_path_to_add) and \
           os.path.isdir(os.path.join(alt_path_to_add, 'medusa_audio_tools')):
            path_to_add = alt_path_to_add
            print(f"Script location: build output. Deduced package container: {path_to_add}")
    except Exception: # Path manipulation might fail
        pass

# Add the determined path to sys.path if valid
if path_to_add:
    print(f"Adding to sys.path: {path_to_add}")
    if path_to_add not in sys.path:
        sys.path.insert(0, path_to_add)
else:
    print(f"Warning: Could not automatically determine a valid path for 'medusa_audio_tools' package.")
    if build_dir_dist_python_original_logic: # If it was calculated
        print(f"  Attempted original logic path: {build_dir_dist_python_original_logic}")
    # To avoid printing alt_path_to_add if it wasn't calculated or relevant:
    if not (path_to_add and path_to_add == build_dir_dist_python_original_logic):
        alt_path_for_warning = os.path.abspath(os.path.join(script_dir, '..'))
        print(f"  Attempted alternative logic path (parent of script dir): {alt_path_for_warning}")
    print("Ensure the project is built and PYTHONPATH or sys.path is set correctly.")
    print(f"Current script directory: {script_dir}")

try:
    from medusa_audio_tools.medusa_audio_tools_cpp import RMSAnalyzer as RMSAnalyzerCpp
    print("Successfully imported RMSAnalyzer from C++ module medusa_audio_tools.medusa_audio_tools_cpp")
except ImportError as e:
    print(f"Error importing C++ module: {e}")
    print("Please ensure the module is built and PYTHONPATH or sys.path is set correctly.")
    print("Attempted to add to sys.path: ", path_to_add)
    print("Current sys.path:")
    for p in sys.path:
        print(f"  {p}")
    RMSAnalyzerCpp = None
    exit(1)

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
        if RMSAnalyzerCpp is None:
            raise ImportError("C++ RMSAnalyzer module (medusa_audio_tools_cpp) could not be loaded.")
        self._analyzer_cpp = RMSAnalyzerCpp(
            window_size=window_size, hop_size=hop_size,
            win_type_str=win_type, zero_padding_factor=zero_padding_factor,
            win_align_str=win_align, norm_type_str=norm_type,
            fixed_norm_multiplier=fixed_norm_multiplier, block_size=block_size
        )

    def process_signal(self, input_signal: np.ndarray) -> np.ndarray:
        if not isinstance(input_signal, np.ndarray):
            raise TypeError("Input signal must be a NumPy array.")
        if input_signal.ndim != 1:
            raise ValueError("Input signal must be 1-dimensional.")
        if input_signal.dtype != np.float32:
            input_signal = input_signal.astype(np.float32)
        return self._analyzer_cpp.process_signal(input_signal)

    @property
    def window_size(self) -> int: return self._analyzer_cpp.window_size
    @property
    def hop_size(self) -> int: return self._analyzer_cpp.hop_size
    @property
    def block_size(self) -> int: return self._analyzer_cpp.block_size

def run_test():
    print("\n--- Running RMSAnalyzer Test ---")
    sample_rate = 44100
    duration = 1.0  # seconds
    frequency = 5.0 # Hz for amplitude modulation
    
    time = np.linspace(0, duration, int(sample_rate * duration), endpoint=False, dtype=np.float32)
    carrier = np.sin(2 * np.pi * 220 * time) # 220 Hz tone
    modulator = (np.sin(2 * np.pi * frequency * time) + 1) / 2 
    test_signal = (carrier * modulator * 0.5).astype(np.float32)

    print(f"Generated test signal: {len(test_signal)} samples, SR={sample_rate}Hz.")

    try:
        win_s = 512
        hop_s = 128
        block_s = 256 

        print(f"Initializing RMSAnalyzer: win={win_s}, hop={hop_s}, block={block_s}, type='hanning'")
        analyzer = RMSAnalyzer(
            window_size=win_s, hop_size=hop_s,
            win_type="hanning", block_size=block_s
        )
        print("RMSAnalyzer initialized successfully.")
        print(f"  Reported window_size: {analyzer.window_size}")
        print(f"  Reported hop_size: {analyzer.hop_size}")
        print(f"  Reported block_size: {analyzer.block_size}")

        print("Processing signal...")
        rms_envelope = analyzer.process_signal(test_signal)
        print(f"Processing complete. RMS envelope length: {len(rms_envelope)}")

        if len(rms_envelope) > 0:
            print(f"First 5 RMS values: {rms_envelope[:5]}")
            print("Test PASSED: RMS envelope generated.")
        else:
            print("Test FAILED: RMS envelope is empty.")
            return False

        # Optional: Plotting for visual verification if matplotlib is available
        try:
            import matplotlib.pyplot as plt
            fig, ax = plt.subplots(2, 1, sharex=True, figsize=(10, 6))
            time_axis_signal = np.linspace(0, duration, len(test_signal), endpoint=False)
            ax[0].plot(time_axis_signal, test_signal, label='Original Signal')
            ax[0].set_title('Original Signal'); ax[0].grid(True); ax[0].legend()
            time_axis_rms = np.linspace(0, duration, len(rms_envelope), endpoint=False)
            ax[1].plot(time_axis_rms, rms_envelope, label='RMS Envelope', color='r')
            ax[1].set_title('RMS Envelope'); ax[1].grid(True); ax[1].legend()
            ax[1].set_xlabel('Time (s)')
            plt.tight_layout()
            # Save plot instead of showing for automated tests, or show if run interactively
            plot_filename = "rms_analyzer_test_plot.png"
            plt.savefig(plot_filename)
            print(f"Plot saved to {plot_filename}")
            # plt.show() 
        except ImportError:
            print("Matplotlib not found. Skipping plot generation.")
        except Exception as e:
            print(f"Error during plotting: {e}")
        return True

    except Exception as e:
        print(f"An error occurred during the test: {e}")
        import traceback
        traceback.print_exc()
        return False

if __name__ == '__main__':
    if RMSAnalyzerCpp is None:
        print("Skipping test as C++ module failed to import.")
    else:
        test_result = run_test()
        if test_result:
            print("\nRMSAnalyzer test completed successfully.")
        else:
            print("\nRMSAnalyzer test FAILED.")
