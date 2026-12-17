// Only allowlisted starting views can set Unreal flags. Runtime input stays in the game.
(() => {
  const views = new Map([
    ['meadow', ['Draw a trail', '-TrailMeadow']],
    ['fork', ['Around the boulder']],
    ['recovery', ['Watch grass recover', '-TrailRecovery']],
  ])
  const view = new URLSearchParams(location.search).get('scene')
  const [title, ...args] = views.get(view) ?? views.get('meadow')
  window.ueExtraArgs = args
  document.title = title + ' · OpenFootpaths · OpenLevelKit'

  const style = document.createElement('link')
  style.rel = 'stylesheet'
  style.href = new URL('traillab.css', document.currentScript.src)
  document.head.append(style)

  window.ue.shell.register({
    show(container) {
      const label = document.createElement('div')
      label.id = 'traillab-title'
      label.textContent = title
      const brand = document.createElement('small')
      brand.textContent = 'OPENLEVELKIT   /   TRAILLAB'
      label.prepend(brand)
      container.append(label)
      document.getElementById('cover').setAttribute('aria-labelledby', label.id)
    },
  })
})()
