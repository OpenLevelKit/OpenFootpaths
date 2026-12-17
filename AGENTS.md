# Developing OpenFootpaths

OpenFootpaths is free MIT software for Unreal Engine 5.9. Contributions from people and AI agents are welcome. Keep the implementation independent and use public documentation and your installed engine APIs. Preserve third-party notices.

- Keep the portable model independent of Unreal. Test distances, timing, deterministic replay, obstacles, fork selection and persistence without an editor. Add a reproducing test for a bug before fixing it.
- Keep player code independent of editor automation. Use the same validation for C++, Blueprint and agent calls. Use centimetres in Unreal, seconds for time and cell coordinates in the portable model.
- Run the checks in README.md. Review captured frames and report measurements with their scene and backend. Keep raw logs, generated settings, credentials and build outputs private.
- Update the relevant guides, examples and agent skill with the code. For every plugin change, including internal work, prepare one companion documentation PR against OpenLevelKit/OpenLevelKit on main. Follow the website's AGENTS.md and README.md and review the public content, tests and privacy checks. Report the URL and any coverage gaps. Only publish, merge or deploy with authorization.
- Review the integration in OpenLevelKit/Showcase too. Pin the tested public commit in Dependencies.json, verify a clean assembly and run the Pinewater Valley regression checks. Keep unreleased pins local. Include the integration in the same website PR.
