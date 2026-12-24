# Chép lời các WAV giọng đọc bằng faster-whisper có sẵn trên máy (CPU), so với câu gốc bằng mắt.
# Dùng: python chep_loi.py <thư mục wav> [small|medium|large-v3]
import glob, os, sys
os.environ['HF_HUB_OFFLINE'] = '1'
from faster_whisper import WhisperModel
m = WhisperModel(sys.argv[2] if len(sys.argv) > 2 else 'small', device='cpu', compute_type='int8', cpu_threads=8)
for f in sorted(glob.glob(os.path.join(sys.argv[1], '*.wav'))):
    s, _ = m.transcribe(f, language='vi', beam_size=5, condition_on_previous_text=False)
    print(os.path.basename(f)[:-4] + '|' + ' '.join(x.text.strip() for x in s), flush=True)
