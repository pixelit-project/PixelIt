import Vue from 'vue'
import VueRouter from 'vue-router'
import Home from '../views/Home.vue'
import Options from '../views/Options.vue'
import SensorsButtons from '../views/SensorsButtons.vue'
import TestArea from '../views/TestArea.vue'
import Statistics from '../views/Statistics.vue'
import Update from '../views/Update.vue'
import FlowGallery from '../views/FlowGallery.vue'
import Gallery from '../views/Gallery.vue'
import Creator from '../views/Creator.vue'
import JsonDesigner from '../views/JsonDesigner.vue'

Vue.use(VueRouter)

const routes = [{
    path: '/',
    name: 'Home',
    component: Home
},
{
    path: '/options',
    name: 'Options',
    component: Options
},
{
    path: '/sensorsbuttons',
    name: 'Sensors & Buttons',
    component: SensorsButtons
},
{
    path: '/testarea',
    name: 'TestArea',
    component: TestArea
},
{
    path: '/statistics',
    name: 'Statistics',
    component: Statistics
},
{
    path: '/update',
    name: 'Update',
    component: Update
},
{
    path: '/gallery',
    name: 'Gallery',
    component: Gallery
},
{
    path: '/flows',
    name: 'FlowGallery',
    component: FlowGallery
},
{
    path: '/creator',
    name: 'Creator',
    component: Creator
},
{
    path: '/jsondesigner',
    name: 'JsonDesigner',
    component: JsonDesigner
},
]

const router = new VueRouter({
    routes
})

router.beforeEach((to, from, next) => {
    if (to.name === 'TestArea' && to.query.tab === 'designer') {
        const query = { ...to.query };
        delete query.tab;
        next({ name: 'JsonDesigner', query, hash: to.hash, replace: true });
        return;
    }
    next();
});

export default router