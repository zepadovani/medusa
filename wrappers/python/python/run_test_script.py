'''
This script runs the test function from the test_rms_analyzer module.
'''
from medusa_audio_tools.test_rms_analyzer import run_test

if __name__ == '__main__':
    print("Running test from run_test_script.py...")
    success = run_test()
    if success:
        print("\nTest executed successfully from run_test_script.py.")
    else:
        print("\nTest FAILED when executed from run_test_script.py.")
