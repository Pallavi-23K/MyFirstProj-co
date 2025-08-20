document.addEventListener('DOMContentLoaded', function() {
  const loginForm = document.getElementById('loginForm');
  if (loginForm) {
    loginForm.addEventListener('submit', function(e) {
      e.preventDefault();
      fetch('/api/login', {
        method: 'POST',
        body: JSON.stringify({
          username: document.getElementById('username').value,
          password: document.getElementById('password').value
        })
      })
      .then(res => res.json())
      .then(data => {
        document.getElementById('loginMsg').textContent = data.status === 'success' ? 'Login successful!' : 'Login failed!';
      });
    });
  }

  const signupForm = document.getElementById('signupForm');
  if (signupForm) {
    signupForm.addEventListener('submit', function(e) {
      e.preventDefault();
      fetch('/api/signup', {
        method: 'POST',
        body: JSON.stringify({
          username: document.getElementById('newusername').value,
          password: document.getElementById('newpassword').value
        })
      })
      .then(res => res.json())
      .then(data => {
        document.getElementById('signupMsg').textContent = data.status === 'success' ? 'Signup successful!' : 'Signup failed!';
      });
    });
  }
});
