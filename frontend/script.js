const $ = id => document.getElementById(id);
const state = {
  map: null, mode: 'end', start: null, end: null,
  startMarker: null, endMarker: null, zoneLayer: null, routeLayer: null,
  selectionLayer: null, zones: [], adminToken: sessionStorage.getItem('resqAdminToken') || null
};

function toast(message) {
  const el = $('toast'); el.textContent = message; el.classList.add('show');
  clearTimeout(toast.timer); toast.timer = setTimeout(() => el.classList.remove('show'), 3000);
}
function esc(value) {
  return String(value ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}
async function api(path, options = {}) {
  const headers = {'Content-Type':'application/json', ...(state.adminToken ? {'X-Admin-Token':state.adminToken} : {}), ...(options.headers || {})};
  const response = await fetch(path, {...options, headers});
  const data = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(data.error || `HTTP ${response.status}`);
  return data;
}
function setMode(mode) {
  state.mode = mode;
  ['start-mode','end-mode','zone-mode'].forEach(id => $(id).classList.toggle('active', id === `${mode}-mode`));
  const messages = {start:'Route start is always your current GPS location. Click Use Current Location or select a destination.',end:'Click the map to select your destination. Route start will be your current GPS location.',zone:'Click the map to pin a disaster report.'};
  $('map-help').textContent = messages[mode];
}
function pointMarker(point, color, label) {
  return L.circleMarker([point.lat,point.lng],{radius:8,color:'#fff',weight:2,fillColor:color,fillOpacity:1})
    .bindPopup(`<b>${esc(label)}</b><br>${point.lat.toFixed(6)}, ${point.lng.toFixed(6)}`);
}
function currentLocationMarker(point, label = 'Your current GPS location') {
  const icon = L.divIcon({
    className: 'gps-arrow-marker',
    html: '<span class="gps-arrow-glow"><svg viewBox="0 0 40 40" aria-hidden="true"><path d="M20 3 L34 35 L20 27 L6 35 Z" fill="#0878ff" stroke="#ffffff" stroke-width="2.5" stroke-linejoin="round"/></svg></span>',
    iconSize: [42, 42], iconAnchor: [21, 21]
  });
  return L.marker([point.lat, point.lng], {icon, keyboard: false, title: label, zIndexOffset: 1000})
    .bindPopup(`<b>${esc(label)}</b><br>${point.lat.toFixed(6)}, ${point.lng.toFixed(6)}`);
}
function drawStartConnector(gps, snap) {
  if (!gps || !snap) return null;
  return L.polyline([[gps.lat, gps.lng], [snap.lat, snap.lng]], {
    color: '#ffad32', weight: 4, opacity: .95, dashArray: '3 7', lineCap: 'round'
  }).bindPopup('GPS location to nearest mapped road segment').addTo(state.routeLayer);
}
function updateSelection() {
  if (state.start) $('start-label').textContent = `${state.start.lat.toFixed(5)}, ${state.start.lng.toFixed(5)}`;
  else $('start-label').textContent = 'Not selected';
  if (state.end) $('end-label').textContent = `${state.end.lat.toFixed(5)}, ${state.end.lng.toFixed(5)}`;
  else $('end-label').textContent = 'Not selected';
  state.selectionLayer.clearLayers();
  if (state.start) currentLocationMarker(state.start, 'Your current GPS location').addTo(state.selectionLayer);
  if (state.end) pointMarker(state.end,'#4ba3ff','Destination point').addTo(state.selectionLayer);
}
function initMap() {
  state.map = L.map('map',{preferCanvas:true}).setView([24.3745,88.6042],13);
  const satellite = L.tileLayer('https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/tile/{z}/{y}/{x}',{maxZoom:19,attribution:'Tiles &copy; Esri, Maxar, Earthstar Geographics, and the GIS User Community'});
  const street = L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png',{maxZoom:19,attribution:'&copy; OpenStreetMap contributors'});
  satellite.addTo(state.map);
  L.control.layers({'Satellite':satellite,'Street Map':street},null,{collapsed:false}).addTo(state.map);
  state.zoneLayer = L.layerGroup().addTo(state.map);
  state.routeLayer = L.layerGroup().addTo(state.map);
  state.selectionLayer = L.layerGroup().addTo(state.map);
  state.map.on('click',e => {
    const p={lat:e.latlng.lat,lng:e.latlng.lng};
    if(state.mode==='start'){toast('Route start is always your live current location. Select a destination instead.');}
    else if(state.mode==='end'){state.end=p;updateSelection();toast('Destination selected.');}
    else {
      $('zone-lat').value=p.lat.toFixed(6);$('zone-lng').value=p.lng.toFixed(6);
      $('report-form').classList.remove('hidden');$('report-message').textContent='Location selected. Complete the form and submit.';
      $('report-form').scrollIntoView({behavior:'smooth',block:'nearest'});
      reverseName(p.lat,p.lng);toast('Disaster report location selected.');
    }
  });
}
async function reverseName(lat,lng) {
  $('zone-name').placeholder='Detecting location name…';
  try {
    const r=await fetch(`https://nominatim.openstreetmap.org/reverse?format=jsonv2&lat=${lat}&lon=${lng}&zoom=18`,{headers:{'Accept-Language':'en'}});
    const d=await r.json();const a=d.address||{};
    const name=[a.neighbourhood,a.suburb,a.village,a.town,a.city_district,a.city].filter(Boolean).filter((v,i,x)=>x.indexOf(v)===i).slice(0,3).join(', ');
    if(name)$('zone-name').value=name; $('zone-name').placeholder='Location name';
  } catch(_){$('zone-name').placeholder='Enter location name';}
}
function renderZones() {
  state.zoneLayer.clearLayers();
  const host=$('zone-list');
  if(!state.zones.length) host.innerHTML='<div class="result muted">No verified Disaster Zones.</div>';
  else host.innerHTML=state.zones.map(z=>`<div class="zone-item"><b>${esc(z.type)} · ${esc(z.locationName||'Location')}</b><small>Severity ${z.severity}/5 · Radius ${Math.round(z.radius)} m</small><br><small>${Number(z.lat).toFixed(5)}, ${Number(z.lng).toFixed(5)}</small><div class="zone-actions"><button class="btn primary" data-route-zone="${z.id}">Get Route</button>${state.adminToken?`<button class="btn danger" data-delete-zone="${z.id}">Delete Zone</button>`:''}</div></div>`).join('');
  state.zones.forEach(z=>{
    const color=z.type==='Flood'?'#35a7ff':z.type==='Fire'?'#ff654f':z.type==='Cyclone'?'#a78bfa':'#ff6478';
    L.circle([z.lat,z.lng],{radius:z.radius,color,weight:2,fillColor:color,fillOpacity:.18}).bindPopup(`<b>${esc(z.type)} Zone</b><br>${esc(z.locationName)}<br>Severity ${z.severity}/5`).addTo(state.zoneLayer);
    L.circleMarker([z.lat,z.lng],{radius:7,color:'#fff',weight:2,fillColor:color,fillOpacity:1}).addTo(state.zoneLayer);
  });
  host.querySelectorAll('[data-route-zone]').forEach(btn=>btn.addEventListener('click',()=>routeToVerifiedZone(Number(btn.dataset.routeZone))));
  host.querySelectorAll('[data-delete-zone]').forEach(btn=>btn.addEventListener('click',()=>removeZone(Number(btn.dataset.deleteZone))));
}
async function refreshState() {
  try {
    const [health,data]=await Promise.all([api('/api/health'),api('/api/state')]);
    $('server-status').textContent='Server online';$('node-count').textContent=Number(data.graph.nodes).toLocaleString();$('road-count').textContent=Number(data.graph.edges).toLocaleString();
    state.zones=data.incidentData.disasters||[];renderZones();
  } catch(e) {$('server-status').textContent='Server offline';toast(e.message);}
}
function drawPath(route,color,weight=6,startSnap=null) {
  if(!route?.found||!route.path?.length)return null;
  const coords=route.path.map(p=>[p.lat,p.lng]);
  if (startSnap) coords.unshift([startSnap.lat, startSnap.lng]);
  return L.polyline(coords,{color,weight,opacity:.95,lineJoin:'round'}).addTo(state.routeLayer);
}
function getCurrentLocation() {
  return new Promise((resolve, reject) => {
    if (!navigator.geolocation) {
      reject(new Error('This browser does not support location access. Enable GPS/location services and use a supported browser.'));
      return;
    }
    navigator.geolocation.getCurrentPosition(
      position => resolve({
        lat: position.coords.latitude,
        lng: position.coords.longitude
      }),
      error => {
        const message = error.code === 1
          ? 'Location permission denied. Allow location access in your browser to calculate a route.'
          : error.code === 2
            ? 'Your current location is unavailable. Turn on device location/GPS and try again.'
            : 'Could not get your current location. Check GPS/location permission and try again.';
        reject(new Error(message));
      },
      { enableHighAccuracy: true, timeout: 20000, maximumAge: 0 }
    );
  });
}

async function calculateRoute() {
  if (!state.end) {
    toast('Select a destination on the map first.');
    return;
  }

  $('route-result').textContent = 'Getting your current location…';
  $('algorithm-panel').classList.add('hidden');
  state.routeLayer.clearLayers();

  try {
    // Every route starts from a fresh GPS reading; a manually selected map point
    // is never used as the route origin.
    state.start = await getCurrentLocation();
    updateSelection();
    state.map.setView([state.start.lat, state.start.lng], 15);
    $('route-result').textContent = 'Running Dijkstra from your current location…';

    const data = await api('/api/route', {
      method: 'POST',
      body: JSON.stringify({
        startLat: state.start.lat,
        startLng: state.start.lng,
        destinationLat: state.end.lat,
        destinationLng: state.end.lng
      })
    });

    if (data.error) {
      $('route-result').innerHTML = `<span class="error">${esc(data.error)}</span>`;
      return;
    }

    const route = data.safe;
    // Always retain the user's selected destination marker. If it is unsafe,
    // show the safe replacement road point separately and connect them visually.
    const startPin = currentLocationMarker(state.start, 'Your current GPS location').addTo(state.routeLayer);
    const startSnap = data.startSnap ? {lat:Number(data.startSnap.lat), lng:Number(data.startSnap.lng)} : null;
    if (startSnap) drawStartConnector(state.start, startSnap);
    const requestedDestinationPin = pointMarker(state.end, '#ff6478', 'Your selected destination').addTo(state.routeLayer);

    let safeDestinationMarker = null;
    const destinationSnapDistance = Number(data.destinationSnap?.distance || 0);
    if (data.destinationSnap && (data.destinationRedirected || destinationSnapDistance > 20)) {
      safeDestinationMarker = L.circleMarker(
        [data.destinationSnap.lat, data.destinationSnap.lng],
        { radius: 10, color: '#fff', weight: 3, fillColor: '#16b8a6', fillOpacity: 1 }
      ).bindPopup(`<b>${data.destinationRedirected ? 'Nearest safe road point' : 'Nearest road approach point'}</b><br>Road-network route ends here`)
       .addTo(state.routeLayer);

      L.polyline(
        [[state.end.lat, state.end.lng], [data.destinationSnap.lat, data.destinationSnap.lng]],
        { color: '#ff6478', weight: 2, dashArray: '5 7', opacity: .9 }
      ).bindPopup(data.destinationRedirected
        ? 'Hazard warning: road route ends outside the Disaster Zone.'
        : 'Off-road connector only; this is not a verified safe walking route.')
       .addTo(state.routeLayer);
    }

    if (!route || !route.found) {
      $('route-result').innerHTML =
        `<span class="error">${data.destinationRedirected ? 'A safe destination point was found, but no connected safe road route reaches it.' : 'No safe route found.'}</span>` +
        '<p class="hint">Try selecting points closer to mapped roads or choose another safe destination. One-way roads and disconnected OSM road segments can affect reachability.</p>';
      const bounds = [state.start, state.end];
      if (data.destinationSnap) bounds.push({lat:data.destinationSnap.lat,lng:data.destinationSnap.lng});
      state.map.fitBounds(L.latLngBounds(bounds.map(p => [p.lat,p.lng])), {padding:[35,35], maxZoom:16});
      return;
    }

    const primaryLine = drawPath(route, '#22d49a', 6, startSnap);
    if (data.alternative?.found) drawPath(data.alternative, '#f2b84b', 4);
    startPin.bringToFront();
    requestedDestinationPin.bringToFront();
    if (safeDestinationMarker) safeDestinationMarker.bringToFront();

    const routeBounds = primaryLine ? primaryLine.getBounds() : L.latLngBounds([]);
    routeBounds.extend([state.start.lat, state.start.lng]);
    routeBounds.extend([state.end.lat, state.end.lng]);
    if (data.destinationSnap) routeBounds.extend([data.destinationSnap.lat, data.destinationSnap.lng]);
    if (startSnap) routeBounds.extend([startSnap.lat, startSnap.lng]);
    state.map.fitBounds(routeBounds, {padding:[35,35], maxZoom:16});

    const redirectNotice = data.destinationRedirected
      ? `<div class="result warning"><b>⚠ Destination is inside or snapped into a Disaster Zone.</b><br>The route ends at the nearest safe road point (teal marker), not inside the danger area. The original selected destination remains marked in red.</div>`
      : (destinationSnapDistance > 20
        ? `<div class="result warning"><b>Destination is away from the mapped road.</b><br>The exact destination remains marked in red. The road route ends at the teal approach point; the dashed connector only shows the straight-line gap and is not a verified walking route.</div>`
        : '');

    $('route-result').innerHTML =
      `${redirectNotice}<b class="success">${data.destinationRedirected ? 'Safe Route to Nearest Safe Point' : 'Shortest Safe Route Found'}</b>` +
      `<div class="route-km">${(route.distance/1000).toFixed(2)} km</div>` +
      `<small>${route.path.length} road nodes · start snap ${Math.round(data.startSnap.distance)} m · destination snap ${Math.round(data.destinationSnap.distance)} m</small>` +
      (data.alternative?.found
        ? `<p class="hint">Alternative safe route: ${(data.alternative.distance/1000).toFixed(2)} km (yellow).</p>`
        : '<p class="hint">No different safe alternative route found.</p>');

    $('explored-count').textContent = Number(route.exploredNodes).toLocaleString();
    $('edge-count').textContent = Number(route.visitedEdges).toLocaleString();
    $('path-count').textContent = route.path.length.toLocaleString();
    $('algorithm-panel').classList.remove('hidden');
    $('algorithm-note').textContent =
      'Dijkstra expands the lowest-cost road node first. Road segments intersecting active Disaster Zones are excluded.';

    toast(data.destinationRedirected
      ? 'Safe route found to the nearest safe road point.'
      : 'Safe route calculated using the local C++ Dijkstra algorithm.');
  } catch (e) {
    $('route-result').innerHTML = `<span class="error">${esc(e.message)}</span>`;
    toast(e.message);
  }
}
async function routeToVerifiedZone(zoneId) {
  const zone = state.zones.find(item => Number(item.id) === Number(zoneId));
  if (!zone) return toast('This verified Disaster Zone is no longer available.');

  toast('Getting your current location…');
  getCurrentLocation().then(async start => {
    const destination = {lat: Number(zone.lat), lng: Number(zone.lng)};
    state.start = start;
    updateSelection();
    state.routeLayer.clearLayers();
    $('algorithm-panel').classList.add('hidden');
    $('route-result').textContent = `Finding a safe road route to ${zone.locationName || 'the selected Disaster Zone'}…`;

    try {
      const data = await api('/api/route', {
        method: 'POST',
        body: JSON.stringify({
          startLat: start.lat,
          startLng: start.lng,
          destinationLat: destination.lat,
          destinationLng: destination.lng
        })
      });

      const zoneCircle = L.circle([destination.lat, destination.lng], {
        radius: Number(zone.radius), color: '#ff6478', weight: 2,
        fillColor: '#ff6478', fillOpacity: .2
      }).bindPopup(`<b>${esc(zone.type)} Disaster Zone</b><br>${esc(zone.locationName || 'Verified Disaster Zone')}<br>Actual reported location`).addTo(state.routeLayer);
      const zonePin = pointMarker(destination, '#ff6478', 'Actual Disaster Zone location').addTo(state.routeLayer);

      if (data.error) {
        $('route-result').innerHTML = `<span class="error">${esc(data.error)}</span><p class="hint">The actual Disaster Zone remains marked on the map. No route has been claimed.</p>`;
        state.map.fitBounds(L.latLngBounds([[start.lat,start.lng],[destination.lat,destination.lng]]), {padding:[35,35], maxZoom:16});
        zonePin.bringToFront();
        return;
      }

      const approach = data.destinationSnap
        ? {lat: Number(data.destinationSnap.lat), lng: Number(data.destinationSnap.lng)}
        : null;
      const snapDistance = Number(data.destinationSnap?.distance || 0);
      const startPin = currentLocationMarker(start).addTo(state.routeLayer);
      const startSnap = data.startSnap ? {lat:Number(data.startSnap.lat), lng:Number(data.startSnap.lng)} : null;
      if (startSnap) drawStartConnector(start, startSnap);
      let approachPin = null;

      if (approach && (snapDistance > 20 || data.destinationRedirected)) {
        approachPin = L.circleMarker([approach.lat, approach.lng], {
          radius: 10, color: '#fff', weight: 3, fillColor: '#16b8a6', fillOpacity: 1
        }).bindPopup('<b>Safe road approach point</b><br>End of the calculated road route').addTo(state.routeLayer);

        L.polyline([[approach.lat, approach.lng], [destination.lat, destination.lng]], {
          color: '#ff6478', weight: 2, dashArray: '5 7', opacity: .95
        }).bindPopup('Straight-line gap only. This is not a verified pedestrian path.').addTo(state.routeLayer);
      }

      if (!data.safe || !data.safe.found) {
        $('route-result').innerHTML = '<span class="error">No connected safe road route was found to this Disaster Zone.</span><p class="hint">The exact Zone and available approach point are marked. Try another starting location; do not enter the hazard area based on this map alone.</p>';
      } else {
        const line = drawPath(data.safe, '#22d49a', 6, startSnap);
        $('route-result').innerHTML =
          `<div class="result warning"><b>⚠ Disaster Zone — use caution</b><br>The green route ends at the nearest safe road approach point, not inside the hazard area. The red marker shows the Zone's exact submitted coordinates. The dashed line is only a straight-line distance, not a confirmed safe footpath.</div>` +
          `<b class="success">Safe road route found</b><div class="route-km">${(data.safe.distance/1000).toFixed(2)} km</div>` +
          `<small>Road nodes: ${data.safe.path.length} · Road-to-Zone gap: ${Math.round(snapDistance)} m</small>`;
        $('explored-count').textContent = Number(data.safe.exploredNodes).toLocaleString();
        $('edge-count').textContent = Number(data.safe.visitedEdges).toLocaleString();
        $('path-count').textContent = data.safe.path.length.toLocaleString();
        $('algorithm-panel').classList.remove('hidden');
        $('algorithm-note').textContent = 'Dijkstra calculates the road route to a safe approach point. The final off-road gap is not a verified walking route.';
        if (line) {
          const bounds = line.getBounds();
          bounds.extend([start.lat,start.lng]);
          bounds.extend([destination.lat,destination.lng]);
          if (approach) bounds.extend([approach.lat,approach.lng]);
          state.map.fitBounds(bounds, {padding:[40,40], maxZoom:16});
        }
        toast('Route to the selected Verified Disaster Zone is ready.');
      }
      startPin.bringToFront();
      if (approachPin) approachPin.bringToFront();
      zoneCircle.bringToBack();
      zonePin.bringToFront();
    } catch (error) {
      $('route-result').innerHTML = `<span class="error">${esc(error.message)}</span>`;
      toast(error.message);
    }
  }).catch(error => {
    toast(error.message);
    $('route-result').textContent = error.message;
  });
}
$('start-mode').addEventListener('click', async () => {
  $('route-result').textContent = 'Getting your current location…';
  try {
    state.start = await getCurrentLocation();
    updateSelection();
    state.map.setView([state.start.lat, state.start.lng], 16);
    toast('Current location set as the route start.');
    $('route-result').textContent = 'Your current location is set. Select a destination on the map.';
    setMode('end');
  } catch (error) {
    toast(error.message);
    $('route-result').textContent = error.message;
  }
});
$('end-mode').addEventListener('click',()=>setMode('end'));
$('zone-mode').addEventListener('click',()=>setMode('zone'));
$('route-btn').addEventListener('click',calculateRoute);
$('locate-btn').addEventListener('click',async()=>{
  try {
    state.start=await getCurrentLocation();
    state.map.setView([state.start.lat,state.start.lng],16);
    updateSelection();
    setMode('end');
    toast('Your current location is set as the route start.');
  } catch(error) {
    toast(error.message);
    $('route-result').textContent=error.message;
  }
});
$('report-form').addEventListener('submit',async e=>{
  e.preventDefault();
  const payload={type:$('zone-type').value,locationName:$('zone-name').value.trim(),lat:Number($('zone-lat').value),lng:Number($('zone-lng').value),radius:Number($('zone-radius').value),severity:Number($('zone-severity').value),details:$('zone-details').value.trim()};
  try{await api('/api/reports',{method:'POST',body:JSON.stringify(payload)});$('report-form').classList.add('hidden');$('report-message').textContent='Submitted successfully. Your report is waiting for admin verification.';$('report-message').className='result success';$('report-form').reset();toast('Disaster report submitted for verification.');setMode('start');}
  catch(err){toast(err.message);}
});
$('admin-open').addEventListener('click',()=>{$('admin-modal').classList.remove('hidden');if(state.adminToken){$('admin-login-form').classList.add('hidden');$('admin-console').classList.remove('hidden');loadPending();}});
$('admin-close').addEventListener('click',()=>$('admin-modal').classList.add('hidden'));
$('admin-login-form').addEventListener('submit',async e=>{e.preventDefault();try{const d=await api('/api/admin/login',{method:'POST',body:JSON.stringify({username:$('admin-username').value,password:$('admin-password').value})});state.adminToken=d.token;sessionStorage.setItem('resqAdminToken',d.token);$('admin-login-form').classList.add('hidden');$('admin-console').classList.remove('hidden');$('admin-open').textContent='Admin Panel';await loadPending();renderZones();toast('Admin login successful.');}catch(err){toast(err.message);}});
async function loadPending(){try{const d=await api('/api/admin/reports');const host=$('pending-list');if(!d.reports.length){host.innerHTML='<div class="result muted">No pending submissions.</div>';return;}host.innerHTML=d.reports.map(r=>`<div class="zone-item"><b>${esc(r.type)} · ${esc(r.locationName)}</b><small>${r.lat.toFixed(5)}, ${r.lng.toFixed(5)} · Severity ${r.severity}/5 · ${Math.round(r.radius)} m</small><p class="hint">${esc(r.details||'No extra details')}</p><div class="zone-actions"><button class="btn primary" data-review="approve" data-id="${r.id}">Approve</button><button class="btn danger" data-review="reject" data-id="${r.id}">Reject</button><button class="btn" data-view="${r.id}">View on map</button></div></div>`).join('');
  host.querySelectorAll('[data-review]').forEach(b=>b.addEventListener('click',()=>reviewReport(Number(b.dataset.id),b.dataset.review)));
  host.querySelectorAll('[data-view]').forEach(b=>b.addEventListener('click',()=>{const r=d.reports.find(x=>x.id===Number(b.dataset.view));if(r){state.map.setView([r.lat,r.lng],16);L.circleMarker([r.lat,r.lng],{radius:9,color:'#fff',fillColor:'#f4b740',fillOpacity:1}).bindPopup('Pending submission').addTo(state.routeLayer).openPopup();}}));
  }catch(e){toast(e.message);}}
async function reviewReport(id,action){try{await api('/api/admin/reports',{method:'POST',body:JSON.stringify({id,action})});await loadPending();await refreshState();toast(action==='approve'?'Disaster Zone approved and published.':'Submission rejected.');}catch(e){toast(e.message);}}
async function removeZone(id){if(!confirm(`Remove verified Disaster Zone #${id}?`))return;try{await api(`/api/disasters?id=${id}`,{method:'DELETE'});await refreshState();toast('Disaster Zone removed.');}catch(e){toast(e.message);}}
$('admin-logout').addEventListener('click',()=>{state.adminToken=null;sessionStorage.removeItem('resqAdminToken');$('admin-console').classList.add('hidden');$('admin-login-form').classList.remove('hidden');$('admin-open').textContent='Admin Login';renderZones();toast('Admin logged out.');});
initMap();setMode('start');refreshState();
