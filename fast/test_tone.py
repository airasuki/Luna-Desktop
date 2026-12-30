"""Test the voice output guard without loading the GPU service or reference audio."""
import ast
import logging
import time
import unittest
from pathlib import Path
from unittest.mock import Mock

import numpy as np


class OutputTest(unittest.TestCase):
    def test_voice_retry(self):
        tree=ast.parse(Path(__file__).with_name('fast_voice.py').read_text('utf8'))
        tree.body=[f for f in tree.body if isinstance(f,ast.FunctionDef) and f.name in ('sustained_tone','render')]
        svc,sf=Mock(),Mock()
        ns=dict(args=Mock(),svc=svc,sf=sf,directory=Path('.'),time=time,logging=logging)
        exec(compile(tree,'fast_voice.py','exec'),ns)
        sr=24000
        tone=np.sin(2*np.pi*230*np.arange(3*sr)/sr)
        quiet=np.zeros_like(tone)
        self.assertFalse(ns['sustained_tone'](tone[:sr],sr))
        self.assertFalse(ns['sustained_tone'](quiet,sr))
        svc.synth.side_effect=[(sr,tone),(sr,quiet),(sr,tone),(sr,tone)]
        ns['render']('test','en','test.wav')
        self.assertIs(sf.write.call_args.args[1],quiet)
        with self.assertRaises(RuntimeError):ns['render']('test','en','test.wav')
        self.assertEqual(svc.synth.call_count,4)
        self.assertEqual(sf.write.call_count,1)


if __name__=='__main__':unittest.main()
