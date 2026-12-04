import { bindings, defineConfig } from "cf/config";

export default defineConfig({
	worker: {
		name: "bsd3-sh",
		compatibilityDate: "2026-12-04",
		entrypoint: "src/worker.mjs",
		workersDev: false,
		previewUrls: false,
		assets: {
			htmlHandling: "force-trailing-slash",
			notFoundHandling: "404-page",
			runWorkerFirst: [
				"/api/*",
			],
		},
		domains: [
			"bsd3.sh",
		],
		env: {
			PACKAGES: bindings.r2({
				name: "bsd3-packages",
			}),
			ASSETS: bindings.assets(),
		},
	},
});
