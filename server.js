import express from "express";
import multer from "multer";
import cors from "cors";
import fs from "fs";
import path from "path";
import "dotenv/config";

import { runPythonScript } from "./services/pythonRunner.js";
import { synthesizeWithGemini } from "./services/geminiService.js";

const app = express();
app.use(cors());
app.use(express.json());

fs.mkdirSync("uploads", { recursive: true });
fs.mkdirSync("results", { recursive: true });

const upload = multer({ dest: "uploads/" });

function saveResultRecord(type, payload) {
  const filename = `${type}_${Date.now()}.json`;
  const outPath = path.join("results", filename);
  fs.writeFileSync(outPath, JSON.stringify(payload, null, 2), "utf-8");
  return outPath;
}

function parseVitalSigns(value) {
  if (value === undefined) return null;

  let reading = value;
  if (typeof value === "string") {
    try {
      reading = JSON.parse(value);
    } catch {
      throw new Error("'vital_signs' phải là JSON hợp lệ");
    }
  }

  if (!reading || typeof reading !== "object" || Array.isArray(reading)) {
    throw new Error("'vital_signs' phải là một object JSON");
  }
  if (reading.status === "WARMING_UP") {
    throw new Error("Vital Signs chưa đủ dữ liệu: daemon đang WARMING_UP");
  }

  const tick = Number(reading.tick);
  const hr = Number(reading.hr ?? reading.hr_raw);
  const spo2 = Number(reading.spo2);
  const torsoDeg = Number(reading.torso_deg);
  if (![tick, hr, spo2, torsoDeg].every(Number.isFinite)) {
    throw new Error("'vital_signs' cần tick, hr (hoặc hr_raw), spo2 và torso_deg dạng số");
  }

  let confidence = null;
  if (reading.confidence !== undefined && reading.confidence !== null) {
    confidence = Number(reading.confidence);
    if (!Number.isFinite(confidence) || confidence < 0 || confidence > 1) {
      throw new Error("'vital_signs.confidence' phải nằm trong khoảng 0 đến 1");
    }
  }

  return {
    tick,
    hr,
    spo2,
    torso_deg: torsoDeg,
    prediction: typeof reading.prediction === "string" ? reading.prediction : "Chưa có nhãn",
    confidence,
    alert: reading.trigger_vlm_hitl === true || reading.uds_dispatched === true,
  };
}

// 1. Endpoint chỉ chẩn đoán lưỡi TCM-Tongue
app.post("/api/analyze/tongue", upload.single("tongue_image"), async (req, res) => {
  try {
    if (!req.file) return res.status(400).json({ error: "Vui lòng gửi file 'tongue_image'" });

    const tongueResult = await runPythonScript("TCM-Tongue/dataset/infer_tongue.py", req.file.path);
    const geminiInsight = await synthesizeWithGemini({
      tongueResult,
      userNote: req.body.note,
    });

    const record = { timestamp: new Date().toISOString(), type: "tongue", tongueResult, geminiInsight };
    const savedTo = saveResultRecord("tongue", record);

    res.json({ saved_to: savedTo, ...record });
  } catch (err) {
    res.status(500).json({ error: err.message });
  }
});

// 2. Endpoint chỉ kiểm tra té ngã / dáng đi
app.post("/api/analyze/fall", upload.single("gait_media"), async (req, res) => {
  try {
    if (!req.file) return res.status(400).json({ error: "Vui lòng gửi file 'gait_media' (ảnh/video)" });

    const fallResult = await runPythonScript("fall-detection-system/infer_fall.py", req.file.path);
    const geminiInsight = await synthesizeWithGemini({
      fallResult,
      userNote: req.body.note,
    });

    const record = { timestamp: new Date().toISOString(), type: "fall", fallResult, geminiInsight };
    const savedTo = saveResultRecord("fall", record);

    res.json({ saved_to: savedTo, ...record });
  } catch (err) {
    res.status(500).json({ error: err.message });
  }
});

// 3. Endpoint HỢP NHẤT: nhận Vital Signs và/hoặc chạy hai mô hình ảnh/video
app.post(
  "/api/analyze/holistic",
  upload.fields([
    { name: "tongue_image", maxCount: 1 },
    { name: "gait_media", maxCount: 1 },
  ]),
  async (req, res) => {
    try {
      const tongueFile = req.files?.tongue_image?.[0];
      const gaitFile = req.files?.gait_media?.[0];
      let vitalSigns;

      try {
        vitalSigns = parseVitalSigns(req.body?.vital_signs);
      } catch (err) {
        return res.status(400).json({ error: err.message });
      }

      if (!tongueFile && !gaitFile && !vitalSigns) {
        return res.status(400).json({
          error: "Cần gửi 'vital_signs', 'tongue_image' hoặc 'gait_media'",
        });
      }

      // Chạy song song 2 mô hình CV
      const [tongueResult, fallResult] = await Promise.all([
        tongueFile ? runPythonScript("TCM-Tongue/dataset/infer_tongue.py", tongueFile.path) : null,
        gaitFile ? runPythonScript("fall-detection-system/infer_fall.py", gaitFile.path) : null,
      ]);

      const geminiInsight = await synthesizeWithGemini({
        tongueResult,
        fallResult,
        vitalSigns,
        userNote: req.body.note,
      });

      const record = {
        timestamp: new Date().toISOString(),
        type: "holistic",
        tongueResult,
        fallResult,
        vitalSigns,
        geminiInsight,
      };
      const savedTo = saveResultRecord("holistic", record);

      res.json({ saved_to: savedTo, ...record });
    } catch (err) {
      res.status(500).json({ error: err.message });
    }
  }
);

const PORT = process.env.PORT || 3000;
app.listen(PORT, () => {
  console.log(`Server TCM + Fall Detection + Vital Signs đang chạy tại http://localhost:${PORT}`);
});