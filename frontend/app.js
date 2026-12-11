const state = {
  token: localStorage.getItem('bb_token') || '',
  user: null,
  activeTab: 'market',
  selectedCategory: 'CAT-ROOT',
  categories: [],
  featuredProduct: null,
  activeConvId: null,
  authMode: 'login'
};

async function api(path, method = 'GET', body = null) {
  const opts = {
    method,
    headers: { 'Content-Type': 'application/json' }
  };
  if (state.token) opts.headers['Authorization'] = 'Bearer ' + state.token;
  if (body) opts.body = JSON.stringify(body);

  const res = await fetch(path, opts);
  const json = await res.json();
  if (!json.ok) throw new Error(json.message || 'Request failed');
  return json;
}

function showToast(msg, isError = false) {
  const el = document.getElementById('toast');
  el.textContent = msg;
  el.className = 'toast' + (isError ? ' error' : '');
  setTimeout(() => el.classList.add('hidden'), 3200);
}

function formatRs(val) {
  return 'Rs. ' + Number(val || 0).toLocaleString('en-PK', { maximumFractionDigits: 0 });
}

function esc(s) {
  return String(s || '').replace(/[&<>"']/g, c => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
  }[c]));
}

async function initApp() {
  if (state.token) {
    try {
      const res = await api('/api/auth/me');
      state.user = res.data.user;
    } catch {
      state.token = '';
      localStorage.removeItem('bb_token');
    }
  }
  renderHeaderAuth();
  renderNavTabs();
  await Promise.all([loadCategories(), loadCoupons(), rotateFeatured(), loadCatalogue(), loadRecent()]);
}

function renderHeaderAuth() {
  const el = document.getElementById('authHeaderArea');
  if (!state.user) {
    el.innerHTML = `<button class="btn btn-primary" onclick="openAuthModal('login')">Sign In / Register</button>`;
  } else {
    el.innerHTML = `
      <span style="font-size:0.86rem">${esc(state.user.name)} <strong>(${esc(state.user.role)})</strong></span>
      <button class="btn btn-secondary btn-sm" onclick="logout()">Logout</button>
    `;
  }
}

function renderNavTabs() {
  const tabs = [{ id: 'market', label: 'Marketplace' }];
  if (state.user) {
    if (state.user.role === 'buyer') tabs.push({ id: 'buyer', label: 'Cart, Rewards & Orders' });
    if (state.user.role === 'seller') tabs.push({ id: 'seller', label: 'Seller Studio' });
    tabs.push({ id: 'chat', label: 'Messages' });
    if (state.user.role === 'admin') tabs.push({ id: 'admin', label: 'Admin Moderation' });
  }
  document.getElementById('navTabs').innerHTML = tabs.map(t =>
    `<button class="nav-tab ${state.activeTab === t.id ? 'active' : ''}" onclick="switchTab('${t.id}')">${t.label}</button>`
  ).join('');
}

async function switchTab(tabId) {
  state.activeTab = tabId;
  document.querySelectorAll('.tab-panel').forEach(p => p.classList.add('hidden'));
  const target = document.getElementById('tab-' + tabId);
  if (target) target.classList.remove('hidden');
  renderNavTabs();

  if (tabId === 'market') {
    await Promise.all([loadCatalogue(), loadRecent()]);
  } else if (tabId === 'buyer') {
    await Promise.all([loadCart(), loadBuyerOrders()]);
  } else if (tabId === 'seller') {
    await loadSellerDashboard();
  } else if (tabId === 'chat') {
    await loadConversations();
  } else if (tabId === 'admin') {
    await loadAdminDashboard();
  }
}

// ==================== MARKETPLACE ====================

async function loadCategories() {
  const res = await api('/api/categories');
  state.categories = res.data.categories || [];
  const ul = document.getElementById('categoryList');
  ul.innerHTML = state.categories.map(c => `
    <li class="${state.selectedCategory === c.id ? 'active' : ''}"
        style="padding-left:${10 + c.depth * 14}px"
        onclick="selectCategory('${c.id}')">
      <span>${c.depth > 0 ? '↳ ' : ''}${esc(c.name)}</span>
      <span>${c.recursiveProductCount}</span>
    </li>
  `).join('');

  const spCat = document.getElementById('spCat');
  if (spCat) {
    spCat.innerHTML = state.categories.filter(c => c.id !== 'CAT-ROOT')
      .map(c => `<option value="${c.id}">${esc(c.name)}</option>`).join('');
  }
}

function selectCategory(catId) {
  state.selectedCategory = catId;
  loadCategories();
  loadCatalogue();
}

async function loadCoupons() {
  const res = await api('/api/coupons');
  document.getElementById('couponsBox').innerHTML = (res.data.coupons || []).map(c => `
    <div class="coupon-pill">
      <strong>${esc(c.code)}</strong> — ${esc(c.description)}
    </div>
  `).join('');
}

async function rotateFeatured() {
  try {
    const res = await api('/api/featured/rotate', 'POST');
    const f = res.data.featured;
    state.featuredProduct = f;
    if (f) {
      document.getElementById('featuredTitle').textContent = f.title;
      document.getElementById('featuredDesc').textContent = f.description;
      document.getElementById('featuredPrice').textContent = formatRs(f.effectivePrice);
      document.getElementById('featuredCycleInfo').textContent =
        'Rotation queue: ' + (res.data.rotation || []).join(' → ');
    }
    refreshDsaIfOpen();
  } catch (e) { /* ignore */ }
}

function viewFeaturedProduct() {
  if (state.featuredProduct) openProductDetails(state.featuredProduct.id);
}

function handleSearch(e) {
  e.preventDefault();
  switchTab('market');
  loadCatalogue();
}

async function loadCatalogue() {
  const q = encodeURIComponent(document.getElementById('searchInput').value.trim());
  const mode = document.getElementById('searchMode').value;
  const sortBy = document.getElementById('sortBy').value;
  const sortOrder = document.getElementById('sortOrder').value;
  const sortAlgo = document.getElementById('sortAlgo').value;
  const cat = encodeURIComponent(state.selectedCategory);

  const res = await api(`/api/products?q=${q}&mode=${mode}&categoryId=${cat}&sortBy=${sortBy}&sortOrder=${sortOrder}&sortAlgo=${sortAlgo}`);
  const products = res.data.products || [];
  document.getElementById('resultCountLabel').textContent = `Showing ${products.length} product(s)`;

  const grid = document.getElementById('productGrid');
  if (!products.length) {
    grid.innerHTML = `<div class="card">No matching products found. Try clearing filters or searching another keyword.</div>`;
  } else {
    grid.innerHTML = products.map(p => `
      <div class="product-card">
        <div>
          <div class="prod-top">
            <span>${esc(p.id)} · ${esc(p.categoryName)}</span>
            <span>${p.stock > 0 ? p.stock + ' in stock' : 'Out of stock'}</span>
          </div>
          <div class="prod-title" onclick="openProductDetails('${p.id}')">${esc(p.title)}</div>
          <div class="prod-shop">by ${esc(p.shopName)} · ${esc(p.condition)}</div>
        </div>
        <div>
          <div class="prod-price-row">
            <span class="prod-price">${formatRs(p.effectivePrice)}</span>
            ${p.discountPercent > 0 ? `<span class="prod-strike">${formatRs(p.price)}</span>` : ''}
          </div>
          <div class="prod-meta">
            <span>★ ${Number(p.avgRating).toFixed(1)} (${p.reviewCount})</span>
            <span>Pop: ${p.popularity}</span>
          </div>
          <div class="prod-actions" style="margin-top:8px">
            <button class="btn btn-secondary btn-sm" onclick="openProductDetails('${p.id}')">Details</button>
            <button class="btn btn-primary btn-sm" onclick="quickAddCart('${p.id}')">Add to Cart</button>
          </div>
        </div>
      </div>
    `).join('');
  }
  refreshDsaIfOpen();
}

async function loadRecent() {
  const sec = document.getElementById('recentSection');
  if (!state.user || state.user.role !== 'buyer') {
    sec.classList.add('hidden');
    return;
  }
  const res = await api('/api/recent');
  const list = res.data.products || [];
  if (!list.length) {
    sec.classList.add('hidden');
    return;
  }
  sec.classList.remove('hidden');
  document.getElementById('recentGrid').innerHTML = list.map(p => `
    <div class="recent-chip" onclick="openProductDetails('${p.id}')">
      <strong>${esc(p.title)}</strong>
      <div class="muted">${formatRs(p.effectivePrice)}</div>
    </div>
  `).join('');
}

async function openProductDetails(productId, graphAlgo = 'bfs') {
  try {
    const res = await api(`/api/product?id=${encodeURIComponent(productId)}&graphAlgo=${graphAlgo}`);
    const p = res.data.product;
    const reviews = res.data.reviews || [];
    const related = res.data.relatedProducts || [];

    document.getElementById('productModalBody').innerHTML = `
      <h2>${esc(p.title)}</h2>
      <p class="muted">${esc(p.id)} · Sold by <strong>${esc(p.shopName)}</strong> (${esc(p.sellerName)}) · ${esc(p.condition)}</p>
      <p>${esc(p.description)}</p>
      <div class="row-gap" style="margin:12px 0">
        <span class="prod-price">${formatRs(p.effectivePrice)}</span>
        <span class="mini-tag">Stock: ${p.stock}</span>
        <span class="mini-tag">★ ${Number(p.avgRating).toFixed(1)} (${p.reviewCount} reviews)</span>
      </div>
      <div class="row-gap">
        <button class="btn btn-primary" onclick="quickAddCart('${p.id}')">Add to Cart</button>
        <button class="btn btn-secondary" onclick="startProductChat('${p.id}')">Chat with Seller</button>
        <button class="btn btn-danger btn-sm" onclick="reportListing('${p.id}')">Report Listing</button>
      </div>
      <hr class="divider" />
      <div class="card-header">
        <h4>Related Products (Graph ${graphAlgo.toUpperCase()})</h4>
        <div class="row-gap">
          <button class="btn btn-sm btn-secondary" onclick="openProductDetails('${p.id}','bfs')">Use BFS</button>
          <button class="btn btn-sm btn-secondary" onclick="openProductDetails('${p.id}','dfs')">Use DFS</button>
        </div>
      </div>
      <div class="recent-strip">
        ${related.length ? related.map(r => `
          <div class="recent-chip" onclick="openProductDetails('${r.id}','${graphAlgo}')">
            <strong>${esc(r.title)}</strong>
            <div class="muted">${formatRs(r.effectivePrice)}</div>
          </div>
        `).join('') : '<span class="muted">No graph neighbors linked.</span>'}
      </div>
      <hr class="divider" />
      <h4>Verified Buyer Reviews</h4>
      ${reviews.length ? reviews.map(r => `
        <div class="list-item">
          <strong>${esc(r.buyerName)}</strong> — ★ ${r.rating}/5
          <div>${esc(r.comment)}</div>
          <small class="muted">${esc(r.createdAt)}</small>
        </div>
      `).join('') : '<p class="muted">No reviews yet. Only buyers with Delivered orders can submit reviews.</p>'}
    `;
    document.getElementById('productModal').classList.remove('hidden');
    loadRecent();
    refreshDsaIfOpen();
  } catch (e) {
    showToast(e.message, true);
  }
}

async function quickAddCart(productId) {
  if (!state.user || state.user.role !== 'buyer') {
    showToast('Please sign in as a Buyer to add items to cart.', true);
    if (!state.user) openAuthModal('login');
    return;
  }
  try {
    await api('/api/cart/add', 'POST', { productId, quantity: 1 });
    showToast('Added to cart (pushed onto Undo Stack).');
    refreshDsaIfOpen();
  } catch (e) {
    showToast(e.message, true);
  }
}

async function startProductChat(productId) {
  if (!state.user || state.user.role !== 'buyer') {
    showToast('Sign in as a Buyer to message the seller.', true);
    return;
  }
  try {
    const res = await api('/api/chats/start', 'POST', {
      productId,
      message: 'Hello, I have a question about this product.'
    });
    closeModal('productModal');
    state.activeConvId = res.data.conversation.id;
    await switchTab('chat');
  } catch (e) {
    showToast(e.message, true);
  }
}

async function reportListing(productId) {
  if (!state.user) return showToast('Sign in to report a listing.', true);
  const reason = prompt('Reason for reporting this listing (e.g. counterfeit, misleading price):');
  if (!reason) return;
  try {
    await api('/api/reports', 'POST', { targetType: 'product', targetId: productId, reason });
    showToast('Report submitted to Admin Moderation.');
  } catch (e) {
    showToast(e.message, true);
  }
}

// ==================== BUYER DASHBOARD ====================

async function loadCart() {
  const coupon = encodeURIComponent(document.getElementById('couponInput').value.trim());
  const res = await api(`/api/cart?coupon=${coupon}`);
  const items = res.data.items || [];
  const p = res.data.pricing;

  const box = document.getElementById('cartItemsBox');
  if (!items.length) {
    box.innerHTML = `<p class="muted">Your cart is empty. Undo stack depth: ${res.data.undoDepth}</p>`;
  } else {
    box.innerHTML = items.map(it => `
      <div class="list-item row-gap" style="justify-content:space-between">
        <div>
          <strong>${esc(it.title)}</strong>
          <div class="muted">${formatRs(it.unitPrice)} × ${it.quantity} (Stock: ${it.stock})</div>
        </div>
        <div class="row-gap">
          <button class="btn btn-secondary btn-sm" onclick="setCartQty('${it.productId}', ${it.quantity - 1})">-</button>
          <strong>${it.quantity}</strong>
          <button class="btn btn-secondary btn-sm" onclick="setCartQty('${it.productId}', ${it.quantity + 1})">+</button>
          <button class="btn btn-danger btn-sm" onclick="setCartQty('${it.productId}', 0)">Remove</button>
        </div>
      </div>
    `).join('');
  }

  document.getElementById('pricingSummary').innerHTML = `
    <div class="pricing-line"><span>Subtotal</span><span>${formatRs(p.subtotal)}</span></div>
    <div class="pricing-line"><span>Coupon Discount</span><span>-${formatRs(p.discountAmount)}</span></div>
    <div class="pricing-line"><span>Delivery Fee</span><span>${formatRs(p.deliveryFee)}</span></div>
    <div class="pricing-line pricing-total"><span>Total</span><span>${formatRs(p.total)}</span></div>
    <small class="muted">${esc(p.couponNote)} · Undo stack depth: ${res.data.undoDepth}</small>
  `;
  if (state.user) {
    document.getElementById('rewardPointsBadge').textContent = (state.user.rewardPoints || 0) + ' pts';
  }
}

async function setCartQty(productId, qty) {
  try {
    await api('/api/cart/set', 'POST', { productId, quantity: qty });
    await loadCart();
    refreshDsaIfOpen();
  } catch (e) {
    showToast(e.message, true);
  }
}

async function undoCart() {
  try {
    await api('/api/cart/undo', 'POST');
    showToast('Last cart action undone (Stack Pop).');
    await loadCart();
    refreshDsaIfOpen();
  } catch (e) {
    showToast(e.message, true);
  }
}

async function placeOrder() {
  try {
    const shippingAddress = document.getElementById('shippingInput').value.trim();
    const couponCode = document.getElementById('couponInput').value.trim();
    const res = await api('/api/checkout', 'POST', { shippingAddress, couponCode });
    showToast(res.message);
    const me = await api('/api/auth/me');
    state.user = me.data.user;
    await Promise.all([loadCart(), loadBuyerOrders(), loadCatalogue()]);
  } catch (e) {
    showToast(e.message, true);
  }
}

async function spinRewards() {
  try {
    const res = await api('/api/rewards/spin', 'POST');
    state.user.rewardPoints = res.data.rewardPoints;
    document.getElementById('rewardPointsBadge').textContent = res.data.rewardPoints + ' pts';
    const box = document.getElementById('luckyDrawResult');
    box.textContent = res.message;
    box.classList.remove('hidden');
  } catch (e) {
    showToast(e.message, true);
  }
}

async function loadBuyerOrders() {
  const res = await api('/api/orders');
  const orders = res.data.orders || [];
  const box = document.getElementById('buyerOrdersBox');
  if (!orders.length) {
    box.innerHTML = '<p class="muted">No orders placed yet.</p>';
    return;
  }
  box.innerHTML = orders.map(o => `
    <div class="list-item">
      <div class="row-gap" style="justify-content:space-between">
        <strong>${esc(o.id)}</strong>
        <span class="mini-tag">${esc(o.status)}</span>
      </div>
      <div class="muted">Total: ${formatRs(o.total)} · Trace: ${esc(o.statusHistory)}</div>
      <div style="margin-top:6px">
        ${o.items.map(it => `
          <div class="row-gap" style="justify-content:space-between; margin:4px 0">
            <span>${esc(it.productTitle)} × ${it.quantity}</span>
            ${o.status === 'Delivered' && !it.reviewed
              ? `<button class="btn btn-sm btn-secondary" onclick="promptReview('${o.id}','${it.productId}')">Write Review</button>`
              : (it.reviewed ? '<small class="muted">Reviewed</small>' : '')}
          </div>
        `).join('')}
      </div>
      <div class="row-gap" style="margin-top:8px">
        ${(o.status === 'Placed' || o.status === 'Confirmed')
          ? `<button class="btn btn-danger btn-sm" onclick="changeOrderStatus('${o.id}','Cancelled')">Cancel Order</button>` : ''}
        ${o.status === 'Delivered'
          ? `<button class="btn btn-secondary btn-sm" onclick="requestReturn('${o.id}')">Request Return</button>` : ''}
      </div>
    </div>
  `).join('');
}

async function promptReview(orderId, productId) {
  const rating = parseInt(prompt('Enter rating (1 to 5):', '5'), 10);
  if (!rating || rating < 1 || rating > 5) return showToast('Rating must be 1..5', true);
  const comment = prompt('Write your honest review comment:', 'Great quality and fast delivery!');
  if (!comment) return;
  try {
    await api('/api/reviews', 'POST', { orderId, productId, rating, comment });
    showToast('Review published!');
    await Promise.all([loadBuyerOrders(), loadCatalogue()]);
  } catch (e) {
    showToast(e.message, true);
  }
}

async function requestReturn(orderId) {
  const reason = prompt('Reason for return/refund request:', 'Damaged packaging or wrong variant');
  if (!reason) return;
  try {
    await api('/api/orders/return', 'POST', { orderId, reason });
    showToast('Return request submitted to Admin.');
    await loadBuyerOrders();
  } catch (e) {
    showToast(e.message, true);
  }
}

// ==================== SELLER STUDIO ====================

async function loadSellerDashboard() {
  const res = await api('/api/seller/dashboard');
  const shop = res.data.shop;
  const products = res.data.products || [];
  const orders = res.data.orders || [];

  document.getElementById('shopProfileForm').innerHTML = shop ? `
    <div class="stack-form">
      <input id="shopNameIn" value="${esc(shop.name)}" placeholder="Shop Name" />
      <input id="shopLocIn" value="${esc(shop.location)}" placeholder="Location" />
      <textarea id="shopDescIn" rows="2">${esc(shop.description)}</textarea>
      <button class="btn btn-secondary btn-sm" onclick="saveShopProfile()">Update Shop Profile</button>
    </div>
  ` : '';

  document.getElementById('sellerQueueInfo').textContent =
    `Pending Placed orders in global CircularArrayQueue: ${res.data.pendingQueueSize}`;

  document.getElementById('sellerOrdersBox').innerHTML = orders.length ? orders.map(o => `
    <div class="list-item">
      <div class="row-gap" style="justify-content:space-between">
        <strong>${esc(o.id)}</strong>
        <span class="mini-tag">${esc(o.status)}</span>
      </div>
      <div class="muted">Buyer: ${esc(o.buyerName)} · ${formatRs(o.total)}</div>
      <div class="muted">Trace: ${esc(o.statusHistory)}</div>
      <div class="row-gap" style="margin-top:8px">
        ${(o.validNextStatuses || []).filter(s => s !== 'ReturnRequested').map(ns =>
          `<button class="btn btn-sm btn-primary" onclick="changeOrderStatus('${o.id}','${ns}')">Mark ${ns}</button>`
        ).join('')}
      </div>
    </div>
  `).join('') : '<p class="muted">No orders for your shop yet.</p>';

  document.getElementById('sellerProductsBox').innerHTML = products.map(p => `
    <div class="list-item row-gap" style="justify-content:space-between">
      <div>
        <strong>${esc(p.id)} · ${esc(p.title)}</strong>
        <div class="muted">Price: ${formatRs(p.price)} (${p.discountPercent}% off) · Stock: ${p.stock} · ${p.active ? 'Active' : 'Inactive'}</div>
      </div>
      <div class="row-gap">
        <button class="btn btn-sm btn-secondary" onclick="quickEditProduct('${p.id}','${esc(p.title)}',${p.price},${p.discountPercent},${p.stock},${p.active})">Edit Price/Stock</button>
      </div>
    </div>
  `).join('');
}

async function saveShopProfile() {
  try {
    await api('/api/seller/shop', 'POST', {
      name: document.getElementById('shopNameIn').value,
      location: document.getElementById('shopLocIn').value,
      description: document.getElementById('shopDescIn').value
    });
    showToast('Shop profile updated.');
  } catch (e) { showToast(e.message, true); }
}

async function createSellerProduct(e) {
  e.preventDefault();
  try {
    await api('/api/seller/products', 'POST', {
      title: document.getElementById('spTitle').value,
      description: document.getElementById('spDesc').value,
      categoryId: document.getElementById('spCat').value,
      condition: document.getElementById('spCond').value,
      price: document.getElementById('spPrice').value,
      discountPercent: document.getElementById('spDisc').value,
      stock: document.getElementById('spStock').value,
      featured: document.getElementById('spFeat').checked ? 'true' : 'false'
    });
    showToast('Product published to catalogue.');
    e.target.reset();
    await Promise.all([loadSellerDashboard(), loadCategories()]);
  } catch (e2) { showToast(e2.message, true); }
}

async function quickEditProduct(id, title, price, disc, stock, active) {
  const newPrice = prompt('New price (Rs.):', price);
  if (newPrice === null) return;
  const newStock = prompt('New stock quantity:', stock);
  if (newStock === null) return;
  try {
    await api('/api/seller/products/update', 'POST', {
      id, title, description: '', price: newPrice, discountPercent: disc, stock: newStock, active: active ? 'true' : 'false'
    });
    showToast('Inventory updated.');
    await loadSellerDashboard();
  } catch (e) { showToast(e.message, true); }
}

async function processQueueOrder() {
  try {
    const res = await api('/api/orders/process-next', 'POST');
    showToast(res.message);
    await loadSellerDashboard();
    refreshDsaIfOpen();
  } catch (e) { showToast(e.message, true); }
}

async function changeOrderStatus(orderId, status) {
  try {
    const res = await api('/api/orders/status', 'POST', { orderId, status });
    showToast(res.message);
    if (state.activeTab === 'seller') await loadSellerDashboard();
    else await loadBuyerOrders();
    refreshDsaIfOpen();
  } catch (e) { showToast(e.message, true); }
}

// ==================== CHAT ====================

async function loadConversations() {
  const res = await api('/api/chats');
  const convs = res.data.conversations || [];
  const listEl = document.getElementById('convList');
  if (!convs.length) {
    listEl.innerHTML = '<p class="muted">No conversations yet. Open any product and click "Chat with Seller".</p>';
    return;
  }
  if (!state.activeConvId) state.activeConvId = convs[0].id;

  listEl.innerHTML = convs.map(c => `
    <div class="list-item" style="cursor:pointer; ${c.id === state.activeConvId ? 'border-color:#f85606;background:#fff7ed' : ''}"
         onclick="selectConv('${c.id}')">
      <strong>${esc(c.productTitle)}</strong>
      <div class="muted">${esc(c.buyerName)} ↔ ${esc(c.sellerName)}</div>
      <small class="muted">${c.messageCount} msg(s) ${c.blocked ? '· BLOCKED' : ''}</small>
    </div>
  `).join('');

  const active = convs.find(c => c.id === state.activeConvId) || convs[0];
  document.getElementById('chatHeader').innerHTML = `
    <span>${esc(active.productTitle)} (${esc(active.buyerName)} ↔ ${esc(active.sellerName)})</span>
    <button class="btn btn-danger btn-sm" onclick="reportConv('${active.id}')">Report Chat</button>
  `;
  const msgBox = document.getElementById('chatMessages');
  msgBox.innerHTML = active.messages.map(m => `
    <div class="msg-bubble ${m.senderId === state.user.id ? 'mine' : ''}">
      <div class="msg-meta">${esc(m.senderName)} · ${esc(m.timestamp)}</div>
      <div>${esc(m.text)}</div>
    </div>
  `).join('');
  msgBox.scrollTop = msgBox.scrollHeight;
}

function selectConv(id) {
  state.activeConvId = id;
  loadConversations();
}

async function sendChatMessage(e) {
  e.preventDefault();
  if (!state.activeConvId) return;
  const input = document.getElementById('chatTextInput');
  const text = input.value.trim();
  if (!text) return;
  try {
    await api('/api/chats/send', 'POST', { conversationId: state.activeConvId, text });
    input.value = '';
    await loadConversations();
    refreshDsaIfOpen();
  } catch (err) { showToast(err.message, true); }
}

async function reportConv(convId) {
  const reason = prompt('Reason for reporting this conversation:', 'Harassment or off-platform scam link');
  if (!reason) return;
  try {
    await api('/api/chats/report', 'POST', { conversationId: convId, reason });
    showToast('Conversation reported to Admin.');
  } catch (err) { showToast(err.message, true); }
}

// ==================== ADMIN ====================

async function loadAdminDashboard() {
  const res = await api('/api/admin/dashboard');
  const reports = res.data.reports || [];
  const users = res.data.users || [];
  const logs = res.data.auditLogs || [];

  document.getElementById('adminReportsBox').innerHTML = reports.length ? reports.map(r => `
    <div class="list-item">
      <div class="row-gap" style="justify-content:space-between">
        <strong>${esc(r.id)} · ${esc(r.targetType)} (${esc(r.targetId)})</strong>
        <span class="mini-tag">${esc(r.status)}</span>
      </div>
      <div>${esc(r.reason)}</div>
      <small class="muted">By ${esc(r.reporterId)} · ${esc(r.resolutionNote)}</small>
      ${r.status === 'Pending' ? `
        <div class="row-gap" style="margin-top:8px">
          ${r.targetType === 'product' ? `<button class="btn btn-danger btn-sm" onclick="resolveRep('${r.id}','remove_listing')">Remove Listing</button>` : ''}
          ${r.targetType === 'chat' ? `<button class="btn btn-danger btn-sm" onclick="resolveRep('${r.id}','block_chat')">Block Chat</button>` : ''}
          ${r.targetType === 'return' ? `<button class="btn btn-primary btn-sm" onclick="resolveRep('${r.id}','approve_refund')">Approve Refund</button>` : ''}
          <button class="btn btn-secondary btn-sm" onclick="resolveRep('${r.id}','dismiss')">Dismiss</button>
        </div>
      ` : ''}
    </div>
  `).join('') : '<p class="muted">No reports submitted.</p>';

  document.getElementById('adminUsersBox').innerHTML = users.map(u => `
    <div class="list-item row-gap" style="justify-content:space-between">
      <div>
        <strong>${esc(u.name)}</strong> (${esc(u.role)})
        <div class="muted">${esc(u.email)} · ${u.active ? 'Active' : 'Suspended'}</div>
      </div>
      ${u.role !== 'admin' ? `
        <button class="btn btn-sm ${u.active ? 'btn-danger' : 'btn-primary'}" onclick="toggleUser('${u.id}')">
          ${u.active ? 'Suspend' : 'Activate'}
        </button>` : ''}
    </div>
  `).join('');

  document.getElementById('adminAuditBox').innerHTML = logs.map(l => `
    <div class="list-item">
      <strong>${esc(l.action)}</strong> on ${esc(l.targetId)} — ${esc(l.detail)}
      <div class="muted">Admin: ${esc(l.adminId)} · ${esc(l.timestamp)}</div>
    </div>
  `).join('');
}

async function resolveRep(reportId, decision) {
  try {
    await api('/api/admin/reports/resolve', 'POST', { reportId, decision, note: 'Reviewed by Admin' });
    showToast('Report resolved and logged.');
    await loadAdminDashboard();
  } catch (e) { showToast(e.message, true); }
}

async function toggleUser(userId) {
  try {
    const res = await api('/api/admin/users/toggle', 'POST', { userId });
    showToast(res.message);
    await loadAdminDashboard();
  } catch (e) { showToast(e.message, true); }
}

// ==================== AUTH MODAL ====================

function openAuthModal(mode = 'login') {
  setAuthMode(mode);
  document.getElementById('authModal').classList.remove('hidden');
}

function closeModal(id) {
  document.getElementById(id).classList.add('hidden');
}

function setAuthMode(mode) {
  state.authMode = mode;
  const body = document.getElementById('authFormBody');
  if (mode === 'login') {
    body.innerHTML = `
      <h3>Sign In</h3>
      <form onsubmit="submitLogin(event)" class="stack-form">
        <input id="authEmail" type="email" placeholder="Email" required />
        <input id="authPass" type="password" placeholder="Password" required />
        <button type="submit" class="btn btn-primary">Sign In</button>
      </form>`;
  } else if (mode === 'register') {
    body.innerHTML = `
      <h3>Create Account</h3>
      <form onsubmit="submitRegister(event)" class="stack-form">
        <input id="regName" placeholder="Full Name" required />
        <input id="regEmail" type="email" placeholder="Email" required />
        <input id="regPass" type="password" placeholder="Password (min 4 chars)" required />
        <select id="regRole" onchange="document.getElementById('regShop').classList.toggle('hidden', this.value !== 'seller')">
          <option value="buyer">Buyer Account</option>
          <option value="seller">Seller Account (with Shop)</option>
        </select>
        <input id="regShop" class="hidden" placeholder="Shop Name (for sellers)" />
        <input id="regHint" placeholder="Security question (e.g. Favorite city?)" value="Favorite city?" />
        <input id="regAns" placeholder="Security answer" required />
        <button type="submit" class="btn btn-primary">Register</button>
      </form>`;
  } else {
    body.innerHTML = `
      <h3>Recover Password</h3>
      <form onsubmit="submitRecover(event)" class="stack-form">
        <input id="recEmail" type="email" placeholder="Registered Email" required />
        <input id="recAns" placeholder="Security Answer" required />
        <input id="recNewPass" type="password" placeholder="New Password" required />
        <button type="submit" class="btn btn-primary">Reset Password</button>
      </form>`;
  }
}

async function submitLogin(e) {
  e.preventDefault();
  await demoLogin(document.getElementById('authEmail').value, document.getElementById('authPass').value);
}

async function demoLogin(email, password) {
  try {
    const res = await api('/api/auth/login', 'POST', { email, password });
    state.token = res.data.token;
    state.user = res.data.user;
    localStorage.setItem('bb_token', state.token);
    closeModal('authModal');
    renderHeaderAuth();
    renderNavTabs();
    showToast('Welcome, ' + state.user.name + '!');
    await switchTab('market');
  } catch (err) { showToast(err.message, true); }
}

async function submitRegister(e) {
  e.preventDefault();
  try {
    const res = await api('/api/auth/register', 'POST', {
      name: document.getElementById('regName').value,
      email: document.getElementById('regEmail').value,
      password: document.getElementById('regPass').value,
      role: document.getElementById('regRole').value,
      shopName: document.getElementById('regShop').value,
      recoveryHint: document.getElementById('regHint').value,
      recoveryAnswer: document.getElementById('regAns').value
    });
    state.token = res.data.token;
    state.user = res.data.user;
    localStorage.setItem('bb_token', state.token);
    closeModal('authModal');
    renderHeaderAuth();
    renderNavTabs();
    showToast('Account registered!');
    await switchTab('market');
  } catch (err) { showToast(err.message, true); }
}

async function submitRecover(e) {
  e.preventDefault();
  try {
    const res = await api('/api/auth/recover', 'POST', {
      email: document.getElementById('recEmail').value,
      recoveryAnswer: document.getElementById('recAns').value,
      newPassword: document.getElementById('recNewPass').value
    });
    showToast(res.message);
    setAuthMode('login');
  } catch (err) { showToast(err.message, true); }
}

async function logout() {
  try { await api('/api/auth/logout', 'POST'); } catch {}
  state.token = '';
  state.user = null;
  state.activeConvId = null;
  localStorage.removeItem('bb_token');
  renderHeaderAuth();
  switchTab('market');
  showToast('Signed out.');
}

// ==================== DSA VIVA DRAWER ====================

function toggleDsaDrawer() {
  const d = document.getElementById('dsaDrawer');
  d.classList.toggle('hidden');
  if (!d.classList.contains('hidden')) refreshDsaSnapshot();
}

function refreshDsaIfOpen() {
  if (!document.getElementById('dsaDrawer').classList.contains('hidden')) {
    refreshDsaSnapshot();
  }
}

async function refreshDsaSnapshot() {
  try {
    const res = await api('/api/dsa/snapshot?productId=PRD-101');
    const d = res.data;
    document.getElementById('dsaDrawerBody').innerHTML = `
      <div class="dsa-card">
        <h4>HashTable (Separate Chaining + DJB2)</h4>
        <div>Indexed Products: <strong>${d.hashTable.productsIndexed}</strong> · Buckets: ${d.hashTable.bucketCount}</div>
        <div>Non-empty Buckets: ${d.hashTable.nonEmptyBuckets} · Collisions: ${d.hashTable.collisions} · Max Chain: ${d.hashTable.maxChainLength}</div>
      </div>
      <div class="dsa-card">
        <h4>Queues &amp; Stacks</h4>
        <div>Pending Order Queue (CircularArrayQueue): <strong>${d.queues.pendingOrderQueueSize}</strong> [${d.queues.pendingOrders.join(', ')}]</div>
        <div>Notification Queue (LinkedQueue): <strong>${d.queues.notificationQueueSize}</strong></div>
        <div>Cart Undo Stack Depth (ArrayStack + LinkedStack): <strong>${d.stacks.cartUndoStackDepth}</strong></div>
      </div>
      <div class="dsa-card">
        <h4>Tree &amp; Product Graph (${esc(d.productGraph.sampleStart)})</h4>
        <div>CategoryTree Nodes: ${d.categoryTree.nodeCount} · Recursive Traversal Steps: ${d.categoryTree.traversalSteps}</div>
        <div>Graph V=${d.productGraph.vertices}, E=${d.productGraph.edges}</div>
        <div>BFS (${d.productGraph.bfsSteps} steps): ${d.productGraph.bfsOrder.join(' → ')}</div>
        <div>DFS (${d.productGraph.dfsSteps} steps): ${d.productGraph.dfsOrder.join(' → ')}</div>
      </div>
      <div class="dsa-card">
        <h4>Recent Executed DSA Operations</h4>
        ${(d.recentMetrics || []).slice(0, 10).map(m => `
          <div class="metric-row">
            <div><strong>${esc(m.structure)}</strong> · ${esc(m.algorithm)} <span style="color:#38bdf8">${esc(m.timeComplexity)}</span></div>
            <div style="color:#94a3b8">op=${esc(m.operation)}, n=${m.inputSize}, steps=${m.steps}</div>
            <div style="color:#cbd5e1">${esc(m.detail)}</div>
          </div>
        `).join('')}
      </div>
    `;
  } catch (e) { /* ignore */ }
}

initApp();
