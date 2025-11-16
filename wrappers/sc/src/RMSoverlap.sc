RMSoverlap : UGen {
    // .ar(inputArray, windowSize, hopSize, windowType, zeroPadFactor, windowAlign, normType, fixedNormMultiplier)
    *ar { arg in=0.0, winSize=1024, hopSize=512, winType=0, zeroPad=0.0, winAlign=0, normType=0, fixedNorm=1.0;
        ^this.multiNew('audio', in, winSize, hopSize, winType, zeroPad, winAlign, normType, fixedNorm)
    }

    // Add .kr if control rate processing is desired, though RMS is typically audio rate.
    // *kr { arg in=0.0, winSize=1024, hopSize=512, winType=0, zeroPad=0.0, winAlign=0, normType=0, fixedNorm=1.0;
    //     ^this.multiNew('control', in, winSize, hopSize, winType, zeroPad, winAlign, normType, fixedNorm)
    // }

    // TODO: Add methods for getting/setting parameters at runtime if needed,
    // which would require corresponding UGen commands in the C++ part.
}
